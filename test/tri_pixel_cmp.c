/* 三角形整像素对比：当前实现（fill_mask_two_edges_line） vs 旧实现（fill_mask_two_edges）
 * 100 万种随机三角形（含被 surf 裁剪、完全出界、退化细条），同一背景逐像素比较。 */
#include <stdio.h>
#include <string.h>
#include <stdint.h>

#include "ipgui_core.h"
#include "ipgui_draw_triangle.h"

#define W 800
#define H 480
#ifndef NCASES
#define NCASES 10000000LL
#endif

extern void ipgui_draw_triangle_old(
    ipgui_surf_t *, ipgui_aabb_t *, ipgui_point_t *, ipgui_point_t *, ipgui_point_t *,
    ipgui_triangle_style_t *);

static uint8_t g_a[W * H * 4];
static uint8_t g_b[W * H * 4];

#ifndef TEST_SEED
#define TEST_SEED 0x5bd1e995u
#endif
static const uint32_t g_seed = TEST_SEED;
static uint32_t g_rng;

static uint32_t rnd(void)
{
    g_rng ^= g_rng << 13;
    g_rng ^= g_rng >> 17;
    g_rng ^= g_rng << 5;
    return g_rng;
}

static int rnd_range(int n)
{
    if (n <= 0) return 0;
    return (int)(rnd() % (uint32_t)n);
}

static void setup_surf(ipgui_surf_t * s, uint8_t * buf)
{
    memset(s, 0, sizeof(*s));
    s->surf.start.x = 0;
    s->surf.start.y = 0;
    s->surf.end.x   = W - 1;
    s->surf.end.y   = H - 1;
    s->color        = buf;
    s->stride       = W * 4;
    s->pix_fmt      = PIX_FMT_BGRA8888;
    s->pix_size     = 4;
}

static void bg_init(uint8_t * p)
{
    int x, y;
    for (y = 0; y < H; y++) for (x = 0; x < W; x++) {
        uint8_t * d = p + ((size_t)y * W + x) * 4;
        if (((x / 40) + (y / 40)) & 1) { d[0]=120; d[1]=90;  d[2]=70;  d[3]=255; }
        else                           { d[0]=210; d[1]=200; d[2]=190; d[3]=255; }
    }
}

int main(void)
{
    ipgui_surf_t sa, sb;
    ipgui_color_t color;
    ipgui_triangle_style_t st;
    long long k = 0;
    long long diffs = 0;

    if (ipgui_mem_module_init() != IPGUI_ERR_OK) { printf("mem init failed\n"); return 1; }

    setup_surf(&sa, g_a);
    setup_surf(&sb, g_b);
    bg_init(g_a);
    memcpy(g_b, g_a, sizeof(g_a));

    color.r = 0xFF; color.g = 0x40; color.b = 0x20; color.a = 0xFF;

    g_rng = g_seed;

    while (k < NCASES) {
        int mode = (int)(rnd() % 100);
        int cx, cy, rx, ry;
        int x[3], y[3];
        int i, j, t;
        int xmin, xmax, ymin, ymax, cx0, cx1, cy0, cy1;
        int opa;

        if (mode < 50) {
            /* 正常/中等尺寸 */
            cx = rnd_range(W);              cy = rnd_range(H);
            rx = 20 + rnd_range(140);       ry = 20 + rnd_range(140);
        } else if (mode < 85) {
            /* 部分越界（顶点可到 surf 外） */
            cx = -250 + rnd_range(1300);
            cy = -250 + rnd_range(980);
            rx = 30 + rnd_range(200);
            ry = 30 + rnd_range(200);
        } else if (mode < 95) {
            /* 贴边小三角形 */
            switch (rnd_range(4)) {
            case 0:  cx = rnd_range(60);        cy = rnd_range(H);         break;
            case 1:  cx = W - 1 - rnd_range(60); cy = rnd_range(H);        break;
            case 2:  cx = rnd_range(W);         cy = rnd_range(60);        break;
            default: cx = rnd_range(W);         cy = H - 1 - rnd_range(60); break;
            }
            rx = 10 + rnd_range(60);
            ry = 10 + rnd_range(60);
        } else {
            /* 完全在 surf 外部 */
            int shift = 100 + rnd_range(1500);
            switch (rnd_range(4)) {
            case 0:  cx = -shift;               cy = rnd_range(H); break;
            case 1:  cx = W + shift;            cy = rnd_range(H); break;
            case 2:  cx = rnd_range(W);         cy = -shift;       break;
            default: cx = rnd_range(W);         cy = H + shift;    break;
            }
            rx = 20 + rnd_range(100);
            ry = 20 + rnd_range(100);
        }

        for (i = 0; i < 3; i ++) {
            x[i] = cx + rnd_range(rx * 2 + 1) - rx;
            y[i] = cy + rnd_range(ry * 2 + 1) - ry;
        }

        /* 3%：退化成共线/细条 */
        if ((rnd() % 100) < 3) {
            y[1] = y[0];
            y[2] = y[0] + rnd_range(3) - 1;
            x[1] = x[0] + 20 + rnd_range(400);
            x[2] = (x[0] + x[1]) / 2 + rnd_range(3) - 1;
        }
        /* 3%：水平上边（两个顶点同 y） */
        if ((rnd() % 100) < 3) {
            y[2] = y[1];
            if (x[2] == x[1]) x[2] = x[1] + 1 + rnd_range(200);
        }
        /* 随机顶点顺序，覆盖不同绕向 */
        if (rnd() & 1) {
            t = x[0]; x[0] = x[1]; x[1] = t;
            t = y[0]; y[0] = y[1]; y[1] = t;
        }

        /* 跳过重复顶点（edge_param_init 在 dx=dy=0 时会除零） */
        if (((x[0] == x[1]) && (y[0] == y[1])) ||
            ((x[0] == x[2]) && (y[0] == y[2])) ||
            ((x[1] == x[2]) && (y[1] == y[2]))) {
            continue;
        }

        k ++;

        opa = ((rnd() % 10) < 7) ? 255 : 100;

        memset(&st, 0, sizeof(st));
        st.paint.type = IPGUI_PAINT_COLOR;
        st.paint.src.color = color;
        st.opacity = (u8_t)opa;
        st.blend_mode = IPGUI_BLEND_NORMAL;

        {
            ipgui_point_t p1, p2, p3;
            p1.x = x[0]; p1.y = y[0];
            p2.x = x[1]; p2.y = y[1];
            p3.x = x[2]; p3.y = y[2];

            ipgui_draw_triangle(&sa, (ipgui_aabb_t *)0, &p1, &p2, &p3, &st);
            ipgui_draw_triangle_old(&sb, (ipgui_aabb_t *)0, &p1, &p2, &p3, &st);
        }

        /* 只比较三角形包围盒与 surf 的交集 */
        xmin = x[0]; xmax = x[0];
        if (x[1] < xmin) xmin = x[1];
        if (x[2] < xmin) xmin = x[2];
        if (x[1] > xmax) xmax = x[1];
        if (x[2] > xmax) xmax = x[2];
        ymin = y[0]; ymax = y[0];
        if (y[1] < ymin) ymin = y[1];
        if (y[2] < ymin) ymin = y[2];
        if (y[1] > ymax) ymax = y[1];
        if (y[2] > ymax) ymax = y[2];

        cx0 = (xmin < 0) ? 0 : xmin;
        cx1 = (xmax > W - 1) ? W - 1 : xmax;
        cy0 = (ymin < 0) ? 0 : ymin;
        cy1 = (ymax > H - 1) ? H - 1 : ymax;
        if ((cx0 > cx1) || (cy0 > cy1)) continue;

        {
            int yy;
            int hit = 0;
            for (yy = cy0; yy <= cy1; yy ++) {
                const uint8_t * pa = g_a + ((size_t)yy * W + cx0) * 4;
                const uint8_t * pb = g_b + ((size_t)yy * W + cx0) * 4;
                if (memcmp(pa, pb, (size_t)(cx1 - cx0 + 1) * 4) != 0) {
                    hit = 1;
                    break;
                }
            }
            if (hit) {
                diffs ++;
                if (diffs <= 5) {
                    int xx, found = 0;
                    for (yy = cy0; (yy <= cy1) && !found; yy ++) {
                        for (xx = cx0; xx <= cx1; xx ++) {
                            const uint8_t * pa = g_a + ((size_t)yy * W + xx) * 4;
                            const uint8_t * pb = g_b + ((size_t)yy * W + xx) * 4;
                            if (memcmp(pa, pb, 4) != 0) {
                                printf("DIFF case=%lld opa=%d tri=(%d,%d)-(%d,%d)-(%d,%d) at=(%d,%d) A=%02x%02x%02x%02x B=%02x%02x%02x%02x\n",
                                       k, opa, x[0],y[0],x[1],y[1],x[2],y[2], xx, yy,
                                       pa[0],pa[1],pa[2],pa[3], pb[0],pb[1],pb[2],pb[3]);
                                found = 1;
                                break;
                            }
                        }
                    }
                }
            }
        }
    }

    printf("cases=%lld diffs=%lld\n", (long long)NCASES, diffs);
    return (diffs == 0) ? 0 : 2;
}
