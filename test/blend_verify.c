/* 百万用例一致性：优化版 ipgui_blend_color vs 上一版逻辑
 * 随机: surf 大小 / color / opacity / dest(可超出surf) / mask_aabb(大于dest) / mask
 * 差 <=2 视为一致
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

#include "ipgui_core.h"
#include "ipgui_color.h"
#include "ipgui_blend.h"
#include "ipgui_blend_color.h"

extern premult_blend_func_t premult_blend_table[];
extern ipgui_err_t ipgui_mem_module_init(void);
extern ipgui_color_t ipgui_color_combine_opacity_and_premultiply(ipgui_color_t * color, u8_t opacity);

#define MAXW 24
#define MAXH 24
#define BUFSZ (MAXW * MAXH * 4)
#define MKSZ  (64 * 64)

static uint8_t g_orig[BUFSZ], g_ref[BUFSZ], g_new[BUFSZ];
static uint8_t g_mask[MKSZ];

static uint32_t g_rng = 0xC0FFEE11u;
static uint32_t xr(void){ g_rng^=g_rng<<13; g_rng^=g_rng>>17; g_rng^=g_rng<<5; return g_rng; }

/* 上一版参考逻辑: 逐像素 premult + blend, 不做 a>2 过滤, 按 surf 裁剪 */
static void ref_region(ipgui_surf_t * surf, uint8_t * buf, ipgui_aabb_t * dest,
                       ipgui_color_t c, u8_t opa, uint8_t * mask, ipgui_aabb_t * mk, int ms)
{
    premult_blend_func_t fn = premult_blend_table[PIX_FMT_BGRA8888];
    int x0 = dest->start.x, y0 = dest->start.y, x1 = dest->end.x, y1 = dest->end.y;
    if (x0 < surf->surf.start.x) x0 = surf->surf.start.x;
    if (y0 < surf->surf.start.y) y0 = surf->surf.start.y;
    if (x1 > surf->surf.end.x) x1 = surf->surf.end.x;
    if (y1 > surf->surf.end.y) y1 = surf->surf.end.y;
    for (int ay = y0; ay <= y1; ay++) {
        for (int ax = x0; ax <= x1; ax++) {
            int px = ax - surf->surf.start.x;
            int py = ay - surf->surf.start.y;
            uint8_t * d = buf + py * surf->stride + px * 4;
            int mx = ax - mk->start.x;
            int my = ay - mk->start.y;
            u8_t mv = mask[my * ms + mx];
            if (mv > 2) {
                u8_t mo = (u8_t)(((uint32_t)opa * mv + 128) >> 8);
                ipgui_color_t pm = ipgui_color_combine_opacity_and_premultiply(&c, mo);
                fn(pm, d, IPGUI_BLEND_NORMAL);
            }
        }
    }
}

int main(void)
{
    if (ipgui_mem_module_init() != IPGUI_ERR_OK) { printf("mem init fail\n"); return 1; }
    if (!premult_blend_table[PIX_FMT_BGRA8888]) { printf("no blend fn\n"); return 1; }

    ipgui_surf_t surf;
    ipgui_aabb_t dest, mk;
    const int N = 1000000;
    long long fail_bytes = 0, total_bytes = 0;
    int maxdiff = 0, first_fail = -1;

    for (int t = 0; t < N; t++) {
        int W = 1 + (int)(xr() % MAXW);
        int H = 1 + (int)(xr() % MAXH);

        memset(&surf, 0, sizeof(surf));
        surf.surf.start.x = 0; surf.surf.start.y = 0;
        surf.surf.end.x = W - 1; surf.surf.end.y = H - 1;
        surf.stride = W * 4; surf.pix_size = 4; surf.pix_fmt = PIX_FMT_BGRA8888;

        ipgui_color_t c;
        c.r = (u8_t)(xr() & 255); c.g = (u8_t)(xr() & 255);
        c.b = (u8_t)(xr() & 255); c.a = (u8_t)(xr() & 255);
        u8_t opa = (u8_t)(3 + (xr() % 253));
        if (t < N / 3) { c.a = 255; opa = 255; }   /* 覆盖 full_solid 直写 */

        /* dest 随机, 允许超出 surf */
        int dx0 = (int)(xr() % (W + 8)) - 4;
        int dy0 = (int)(xr() % (H + 8)) - 4;
        int dx1 = dx0 + (int)(xr() % (W + 1));
        int dy1 = dy0 + (int)(xr() % (H + 1));
        dest.start.x = (ipgui_coord_t)dx0; dest.start.y = (ipgui_coord_t)dy0;
        dest.end.x   = (ipgui_coord_t)dx1; dest.end.y   = (ipgui_coord_t)dy1;

        /* mask_aabb 必须 >= dest */
        mk.start.x = (ipgui_coord_t)(dx0 - (int)(xr() % 3));
        mk.start.y = (ipgui_coord_t)(dy0 - (int)(xr() % 3));
        mk.end.x   = (ipgui_coord_t)(dx1 + (int)(xr() % 3));
        mk.end.y   = (ipgui_coord_t)(dy1 + (int)(xr() % 3));
        int ms = (int)mk.end.x - (int)mk.start.x + 1;
        int mh = (int)mk.end.y - (int)mk.start.y + 1;
        if (ms < 1) ms = 1;
        if (mh < 1) mh = 1;
        if (ms * mh > MKSZ) continue;   /* 防御: 超出则跳过 */

        for (int i = 0; i < W * H * 4; i++) g_orig[i] = (uint8_t)(xr() & 255);
        for (int i = 0; i < ms * mh; i++)   g_mask[i] = (uint8_t)(xr() & 255);

        memcpy(g_ref, g_orig, (size_t)W * H * 4);
        memcpy(g_new, g_orig, (size_t)W * H * 4);

        ref_region(&surf, g_ref, &dest, c, opa, g_mask, &mk, ms);

        surf.color = g_new;
        ipgui_blend_color(&surf, NULL, &dest, c, opa, g_mask, &mk, IPGUI_BLEND_NORMAL);

        for (int i = 0; i < W * H * 4; i++) {
            int df = (int)g_ref[i] - (int)g_new[i];
            if (df < 0) df = -df;
            total_bytes++;
            if (df > 2) {
                fail_bytes++;
                if (first_fail < 0) {
                    first_fail = t;
                    printf("FIRST_FAIL t=%d W=%d H=%d off=%d ref=%d new=%d | c(%d,%d,%d,%d) opa=%d dest(%d,%d,%d,%d) mk(%d,%d,%d,%d)\n",
                           t, W, H, i, g_ref[i], g_new[i], c.r, c.g, c.b, c.a, opa,
                           dest.start.x, dest.start.y, dest.end.x, dest.end.y,
                           mk.start.x, mk.start.y, mk.end.x, mk.end.y);
                }
            }
            if (df > maxdiff) maxdiff = df;
        }
    }

    printf("cases=%d total_bytes=%lld fail_bytes=%lld (%.6f%%) maxdiff=%d first_fail=%d\n",
           N, total_bytes, fail_bytes, (double)fail_bytes * 100.0 / (double)total_bytes, maxdiff, first_fail);
    printf("%s\n", (fail_bytes == 0) ? "RESULT: CONSISTENT (all diffs <= 2)" : "RESULT: DIFF FOUND");
    return 0;
}
