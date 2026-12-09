/* opa255 填充微基准：IPGUI fill_color vs IPGUI blend_color(mask) vs LVGL rect fill
 * 只测“把一块矩形填成同一个颜色”本身，不包含三角形/圆的 mask 生成和扫描线逻辑。
 * 5 轮取平均，单位 µs/次。 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <windows.h>

#include "ipgui_core.h"
#include "ipgui_color.h"
#include "ipgui_blend.h"

#include "lvgl.h"
#include "draw/sw/lv_draw_sw.h"
#include "core/lv_refr.h"

#define W 800
#define H 480

extern ipgui_err_t ipgui_mem_module_init(void);

static uint8_t g_buf[W * H * 4];
static uint8_t g_mask[W * H];
static ipgui_surf_t g_surf;
static ipgui_color_t g_color;
static lv_draw_sw_ctx_t g_ctx;
static lv_area_t g_area;
static lv_disp_draw_buf_t g_draw_buf;
static lv_disp_drv_t g_disp_drv;
static LARGE_INTEGER g_freq;

static void flush_cb(lv_disp_drv_t * drv, const lv_area_t * area, lv_color_t * color_p)
{
    (void)drv; (void)area; (void)color_p;
}

static void gfx_fill(ipgui_aabb_t * box, int opa)
{
    ipgui_fill_color(&g_surf, (ipgui_aabb_t *)0, box, g_color,
                     (u8_t)opa, IPGUI_BLEND_NORMAL);
}

static void gfx_blend_mask(ipgui_aabb_t * box, int opa)
{
    ipgui_blend_color(&g_surf, (ipgui_aabb_t *)0, box, g_color,
                      (u8_t)opa, g_mask, box, IPGUI_BLEND_NORMAL);
}

static void lv_fill(ipgui_aabb_t * box, int opa)
{
    lv_draw_rect_dsc_t dsc;
    lv_area_t area;
    lv_draw_rect_dsc_init(&dsc);
    dsc.bg_color = lv_color_hex(0xFF4020);
    dsc.bg_opa = (lv_opa_t)opa;
    dsc.radius = 0;
    dsc.blend_mode = LV_BLEND_MODE_NORMAL;
    area.x1 = box->start.x; area.y1 = box->start.y;
    area.x2 = box->end.x;   area.y2 = box->end.y;
    lv_draw_rect((lv_draw_ctx_t *)&g_ctx, &dsc, &area);
}

typedef void (*fill_fn)(ipgui_aabb_t *, int);

static double bench(fill_fn fn, ipgui_aabb_t * box, int opa, int iters)
{
    LARGE_INTEGER t0, t1;
    int i;
    for (i = 0; i < 20; i++) fn(box, opa);
    QueryPerformanceCounter(&t0);
    for (i = 0; i < iters; i++) fn(box, opa);
    QueryPerformanceCounter(&t1);
    return (double)(t1.QuadPart - t0.QuadPart) * 1000000.0 / g_freq.QuadPart / iters;
}

int main(int argc, char ** argv)
{
    int opa = (argc > 1) ? atoi(argv[1]) : 255;
    static const struct { const char * name; int w, h; } cases[] = {
        { "16x16",    16,  16 },
        { "64x64",    64,  64 },
        { "200x100", 200, 100 },
        { "400x300", 400, 300 },
        { "800x480", 800, 480 },
    };
    const int n = (int)(sizeof(cases) / sizeof(cases[0]));
    int i, r;
    lv_disp_t * disp;

    QueryPerformanceFrequency(&g_freq);
    if (ipgui_mem_module_init() != IPGUI_ERR_OK) { printf("mem init failed\n"); return 1; }

    memset(&g_surf, 0, sizeof(g_surf));
    g_surf.surf.start.x = 0; g_surf.surf.start.y = 0;
    g_surf.surf.end.x = W - 1; g_surf.surf.end.y = H - 1;
    g_surf.color = g_buf; g_surf.stride = W * 4;
    g_surf.pix_fmt = PIX_FMT_BGRA8888; g_surf.pix_size = 4;
    g_color.r = 0xFF; g_color.g = 0x40; g_color.b = 0x20; g_color.a = 0xFF;
    memset(g_mask, 0xFF, sizeof(g_mask));

    lv_init();
    lv_disp_draw_buf_init(&g_draw_buf, (lv_color_t *)g_buf, NULL, W * H);
    lv_disp_drv_init(&g_disp_drv);
    g_disp_drv.hor_res = W; g_disp_drv.ver_res = H;
    g_disp_drv.draw_buf = &g_draw_buf; g_disp_drv.flush_cb = flush_cb;
    disp = lv_disp_drv_register(&g_disp_drv);
    _lv_refr_set_disp_refreshing(disp);

    memset(&g_ctx, 0, sizeof(g_ctx));
    lv_draw_sw_init_ctx(NULL, (lv_draw_ctx_t *)&g_ctx);
    g_area.x1 = 0; g_area.y1 = 0; g_area.x2 = W - 1; g_area.y2 = H - 1;
    g_ctx.base_draw.buf = g_buf;
    g_ctx.base_draw.buf_area = &g_area;
    g_ctx.base_draw.clip_area = &g_area;

    printf("case,w,h,gfx_fill_us,gfx_mask255_us,lv_fill_us,mask_vs_lv\n");
    for (i = 0; i < n; i++) {
        ipgui_aabb_t box;
        double sg = 0, sm = 0, sl = 0;
        long long px = (long long)cases[i].w * cases[i].h;
        int iters = (int)(30000000LL / px);
        if (iters < 100) iters = 100;
        if (iters > 20000) iters = 20000;

        box.start.x = 0; box.start.y = 0;
        box.end.x = cases[i].w - 1; box.end.y = cases[i].h - 1;

        for (r = 0; r < 5; r++) {
            sg += bench(gfx_fill,       &box, opa, iters);
            sm += bench(gfx_blend_mask, &box, opa, iters);
            sl += bench(lv_fill,        &box, opa, iters);
        }
        sg /= 5.0; sm /= 5.0; sl /= 5.0;
        printf("%s,%d,%d,%.3f,%.3f,%.3f,%.2f\n",
               cases[i].name, cases[i].w, cases[i].h, sg, sm, sl,
               (sl > 0) ? sm / sl : 0.0);
        fflush(stdout);
    }
    return 0;
}
