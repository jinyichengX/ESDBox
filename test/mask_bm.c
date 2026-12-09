/*
 * 圆角(corner) mask 生成/取用基准：IPGUI vs LVGL 8.3.11
 *
 * 两种测法：
 *  A) BLOCK : 产出一整块 r x r 的左上角圆角 mask（走两端真实 API）
 *       - IPGUI: ipgui_fetch_ring_mask(x,y,ir=0,er=r,step=1,mask,len) 逐行
 *       - LVGL : lv_draw_mask_radius_init + lv_draw_mask_add + lv_draw_mask_apply 逐行
 *       COLD = 每次产块前清空 cache（强制重新生成）
 *       HOT  = cache 常驻（命中，只做查表+逐点产出）
 *  B) PURE  : 只测圆角 mask 表结构的生成（不含逐点产出）
 *       - IPGUI: ipgui_gen_corner_mask_cache_item
 *       - LVGL : lv_draw_mask_radius_init (cache miss -> circ_calc_aa4)
 *
 * 注意: IPGUI 生产路径 r<7 走静态预置表、r>=7 走 corner cache；
 *       r<=2 直接调 gen 会死循环(生产经静态表规避)，故 PURE/BLOCK 从 r=3 起。
 */
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <windows.h>

#include "ipgui_core.h"
#include "ipgui_ring_mask.h"

#include "lvgl.h"
#include "draw/lv_draw_mask.h"

/* ---- IPGUI 内部符号 ---- */
extern struct list_head g_out_corner_mask_cache;
extern void out_corner_param_init(corner_param_t * p, ipgui_coord_t r);
extern corner_mask_cache_item_t * ipgui_gen_corner_mask_cache_item(corner_param_t * p);
extern void ipgui_free_corner_mask_item(void * p);
extern ipgui_err_t ipgui_mem_module_init(void);

#define MAXR 96

static LARGE_INTEGER g_freq;

static double now_us(void)
{
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return (double)t.QuadPart * 1e6 / (double)g_freq.QuadPart;
}

static void ig_clean_cache(void)
{
    struct list_head * iter = g_out_corner_mask_cache.next;
    while (iter != &g_out_corner_mask_cache) {
        struct list_head * next = iter->next;
        corner_mask_cache_item_t * item =
            list_entry(iter, corner_mask_cache_item_t, node);
        list_del(&item->node);
        ipgui_free_corner_mask_item(item);
        iter = next;
    }
}

/* ===================== A) BLOCK: r x r corner mask ===================== */

/* IPGUI: 逐行 fetch 左上角 r x r 区域 */
static double bench_ig_block(int r, int N, int cold)
{
    uint8_t line[MAXR + 8];
    double total = 0.0;

    for (int k = 0; k < N; k++) {
        if (cold) ig_clean_cache();

        double a = now_us();
        for (int y = 1; y <= r; y++) {
            ipgui_fetch_ring_mask(1, (ipgui_coord_t)y, 0, (ipgui_coord_t)r,
                                  1, line, (u16_t)r);
        }
        double b = now_us();
        total += (b - a);
    }
    ig_clean_cache();
    return total / N;
}

/* LVGL: init + add + apply 逐行产出左上角 r x r 区域 */
static double bench_lv_block(int r, int N, int cold)
{
    static uint8_t maskbuf[MAXR + 8];
    lv_area_t rect;
    rect.x1 = 0; rect.y1 = 0;
    rect.x2 = 4 * r + 8; rect.y2 = 4 * r + 8;

    if (cold) _lv_draw_mask_cleanup();

    double total = 0.0;
    for (int k = 0; k < N; k++) {
        if (cold) _lv_draw_mask_cleanup();

        double a = now_us();
        lv_draw_mask_radius_param_t param;
        lv_draw_mask_radius_init(&param, &rect, (lv_coord_t)r, false);
        int16_t id = lv_draw_mask_add(&param, NULL);
        for (int y = 0; y < r; y++) {
            memset(maskbuf, 0xff, (size_t)r);
            lv_draw_mask_apply(maskbuf, rect.x1, rect.y1 + (lv_coord_t)y, (lv_coord_t)r);
        }
        lv_draw_mask_remove_id(id);
        lv_draw_mask_free_param(&param);
        double b = now_us();
        total += (b - a);
    }

    if (cold) _lv_draw_mask_cleanup();
    return total / N;
}

/* ===================== B) PURE: 仅表结构生成 ===================== */

static double bench_ig_pure(int r, int N)
{
    double total = 0.0;
    for (int k = 0; k < N; k++) {
        ig_clean_cache();
        corner_param_t p;
        out_corner_param_init(&p, (ipgui_coord_t)r);

        double a = now_us();
        corner_mask_cache_item_t * item = ipgui_gen_corner_mask_cache_item(&p);
        double b = now_us();
        total += (b - a);

        if (item) {
            list_del(&item->node);
            ipgui_free_corner_mask_item(item);
        }
    }
    ig_clean_cache();
    return total / N;
}

static double bench_lv_pure(int r, int N)
{
    double total = 0.0;
    lv_area_t rect;
    rect.x1 = 0; rect.y1 = 0;
    rect.x2 = 4 * r + 8; rect.y2 = 4 * r + 8;

    for (int k = 0; k < N; k++) {
        _lv_draw_mask_cleanup();

        lv_draw_mask_radius_param_t param;
        double a = now_us();
        lv_draw_mask_radius_init(&param, &rect, (lv_coord_t)r, false);
        double b = now_us();
        total += (b - a);

        lv_draw_mask_free_param(&param);
    }
    _lv_draw_mask_cleanup();
    return total / N;
}

/* 预热 LVGL cache（让同半径常驻，供 HOT 命中） */
static void lv_prewarm(int r)
{
    lv_area_t rect;
    rect.x1 = 0; rect.y1 = 0;
    rect.x2 = 4 * r + 8; rect.y2 = 4 * r + 8;
    lv_draw_mask_radius_param_t param;
    lv_draw_mask_radius_init(&param, &rect, (lv_coord_t)r, false);
    lv_draw_mask_free_param(&param);
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    QueryPerformanceFrequency(&g_freq);

    if (ipgui_mem_module_init() != IPGUI_ERR_OK) { printf("ipgui mem init failed\n"); return 1; }
    lv_init();

    int radii[] = {3, 4, 8, 16, 24, 32, 48, 64, 80};
    int n = (int)(sizeof(radii) / sizeof(radii[0]));
    int N = 200;

    /* 预热 */
    bench_ig_block(16, 5, 0);
    bench_lv_block(16, 5, 0);

    printf("=== corner mask: IPGUI vs LVGL 8.3.11, O2, N=%d avg ===\n", N);
    printf("=== BLOCK = produce whole r x r corner mask (real API path) ===\n\n");

    printf("--- BLOCK COLD (cache cleared each time) ---\n");
    printf("%-4s %12s %12s %9s %s\n", "r", "IPGUI(us)", "LVGL(us)", "ig/lv", "faster");
    printf("%-4s %12s %12s %9s %s\n", "---", "---------", "--------", "-----", "------");
    for (int i = 0; i < n; i++) {
        int r = radii[i];
        double ig = bench_ig_block(r, N, 1);
        double lv = bench_lv_block(r, N, 1);
        double ratio = (lv > 0) ? ig / lv : 0.0;
        printf("%-4d %12.2f %12.2f %9.2f %s\n", r, ig, lv, ratio,
               ratio < 1.0 ? "IPGUI" : (ratio > 1.0 ? "LVGL" : "tie"));
    }

    printf("\n--- BLOCK HOT (cache resident / hit) ---\n");
    printf("%-4s %12s %12s %9s %s\n", "r", "IPGUI(us)", "LVGL(us)", "ig/lv", "faster");
    printf("%-4s %12s %12s %9s %s\n", "---", "---------", "--------", "-----", "------");
    for (int i = 0; i < n; i++) {
        int r = radii[i];
        uint8_t tmp[MAXR + 8];
        ig_clean_cache();
        ipgui_fetch_ring_mask(1, 1, 0, (ipgui_coord_t)r, 1, tmp, (u16_t)r); /* prewarm */
        lv_prewarm(r);

        double ig = bench_ig_block(r, N, 0);
        double lv = bench_lv_block(r, N, 0);
        double ratio = (lv > 0) ? ig / lv : 0.0;
        printf("%-4d %12.2f %12.2f %9.2f %s\n", r, ig, lv, ratio,
               ratio < 1.0 ? "IPGUI" : (ratio > 1.0 ? "LVGL" : "tie"));
    }

    printf("\n--- PURE table generation, COLD (no per-pixel output) ---\n");
    printf("%-4s %12s %12s %9s %s\n", "r", "IPGUI(us)", "LVGL(us)", "ig/lv", "faster");
    printf("%-4s %12s %12s %9s %s\n", "---", "---------", "--------", "-----", "------");
    for (int i = 0; i < n; i++) {
        int r = radii[i];
        double ig = bench_ig_pure(r, N);
        double lv = bench_lv_pure(r, N);
        double ratio = (lv > 0) ? ig / lv : 0.0;
        printf("%-4d %12.3f %12.3f %9.2f %s\n", r, ig, lv, ratio,
               ratio < 1.0 ? "IPGUI" : (ratio > 1.0 ? "LVGL" : "tie"));
    }

    return 0;
}
