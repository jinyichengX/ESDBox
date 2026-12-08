/* fill_mask_two_edges（原版） vs fill_mask_two_edges_line（行 mask 重写版）
 * 数千万组随机参数，逐字节比较两者生成的 mask；一致后再比较耗时。 */
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <windows.h>

#include "ipgui_core.h"

/* 直接包含实现文件，以访问两个 file-static 函数 */
#include "ipgui_draw_triangle.c"

#define MAXLEN      4096
#define NCASES 20000000LL

static u8_t  g_a[MAXLEN];
static u8_t  g_b[MAXLEN];
static volatile uint32_t g_sink;

static const uint32_t g_seed = 0x1234567u;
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

typedef struct {
    ipgui_edge_param_t              p;
    ipgui_edge_halfplane_mask_dsc_t dsc;
} edge_ctx_t;

static void gen_edge(edge_ctx_t * e, edge_halfplane_dir_t dir)
{
    int x1, y1, x2, y2, y;
    int adx, ady, ymin, ymax;
    int cat = (int)(rnd() % 100);

    if (cat < 55) {
        x1 = rnd_range(8001) - 4000;  x2 = rnd_range(8001) - 4000;
        y1 = rnd_range(1601) - 400;   y2 = rnd_range(1601) - 400;
    } else if (cat < 70) {
        /* 陡边 */
        x1 = rnd_range(8001) - 4000;  x2 = x1 + rnd_range(201) - 100;
        y1 = rnd_range(1001) - 500;   y2 = rnd_range(1001) - 500;
    } else if (cat < 85) {
        /* 极缓边 */
        x1 = rnd_range(8001) - 4000;  x2 = rnd_range(8001) - 4000;
        y1 = rnd_range(41) - 20;      y2 = y1 + rnd_range(7) - 3;
    } else {
        /* 极陡边 */
        x1 = rnd_range(8001) - 4000;  x2 = x1 + rnd_range(7) - 3;
        y1 = rnd_range(3001) - 1500;  y2 = rnd_range(3001) - 1500;
    }

    /* 水平边 */
    if ((rnd() % 20) == 0) {
        y2 = y1;
        if (x2 == x1) x2 = x1 + 1 + rnd_range(500);
    }
    if ((x1 == x2) && (y1 == y2)) x2 = x1 + 1;

    adx = IPGUI_ABS(x2 - x1);
    ady = IPGUI_ABS(y2 - y1);
    ymin = (y1 < y2) ? y1 : y2;
    ymax = (y1 > y2) ? y1 : y2;

    if (adx >= ady) {
        /* 缓边：y 必须靠近边，避免 x_start 漂移导致 s32 定点溢出 */
        y = ymin - 10 + rnd_range(ymax - ymin + 21);
    } else {
        switch (rnd() % 10) {
        case 0: case 1: case 2: case 3: case 4: case 5:
            y = ymin + rnd_range(ymax - ymin + 1);
            break;
        case 6: case 7: case 8:
            y = ymin - 800 + rnd_range(ymax - ymin + 1601);
            break;
        default:
            y = rnd_range(4001) - 2000;
            break;
        }
    }

    e->p = ipgui_edge_param_init(
        (ipgui_edge_coord_t)x1 * 64, (ipgui_edge_coord_t)y1 * 64,
        (ipgui_edge_coord_t)x2 * 64, (ipgui_edge_coord_t)y2 * 64);
    ipgui_gen_edge_halfplane_mask_dsc(&e->dsc, dir, &e->p, y);
}

static double now_us(LARGE_INTEGER freq)
{
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return (double)t.QuadPart * 1000000.0 / (double)freq.QuadPart;
}

int main(void)
{
    edge_ctx_t er, el;
    LARGE_INTEGER freq;
    long long cases = 0, pixels = 0, diffs = 0;
    int i, len, sx;

    QueryPerformanceFrequency(&freq);

    /* 1) 正确性 */
    g_rng = g_seed;
    while (cases < NCASES) {
        cases ++;

        gen_edge(&er, EDGE_HALFPLANE_DIR_RIGHT);
        gen_edge(&el, EDGE_HALFPLANE_DIR_LEFT);

        switch (rnd() % 100) {
        case 0: case 1: case 2: case 3: case 4: case 5: case 6: case 7: case 8: case 9:
        case 10: case 11: case 12: case 13: case 14: case 15: case 16: case 17: case 18: case 19:
        case 20: case 21: case 22: case 23: case 24: case 25: case 26: case 27: case 28: case 29:
        case 30: case 31: case 32: case 33: case 34: case 35: case 36: case 37: case 38: case 39:
        case 40: case 41: case 42: case 43: case 44: case 45: case 46: case 47: case 48: case 49:
        case 50: case 51: case 52: case 53: case 54: case 55: case 56: case 57: case 58: case 59:
            len = 1 + rnd_range(600);
            break;
        default:
            len = 1 + rnd_range(2000);
            break;
        }

        switch (rnd() % 10) {
        case 0: case 1: case 2:
            sx = er.dsc.x_start - rnd_range(40);              /* 左侧 AA 区起点 */
            break;
        case 3: case 4:
            sx = el.dsc.x_start - rnd_range(40);              /* 右侧 AA 区起点 */
            break;
        case 5: case 6:
            sx = (er.dsc.x_start + el.dsc.x_start) / 2 - len / 2;
            break;
        case 7: case 8:
            sx = -2000 + rnd_range(5001);                     /* 随机、可越界 */
            break;
        default:
            sx = er.dsc.x_start - 500 + rnd_range(1001);
            break;
        }

        pixels += len;

        fill_mask_two_edges(g_a, sx, len, &er.dsc, &el.dsc);
        fill_mask_two_edges_line(g_b, sx, len, &er.dsc, &el.dsc);

        if (memcmp(g_a, g_b, (size_t)len) != 0) {
            diffs ++;
            if (diffs <= 10) {
                int k = 0;
                while ((k < len) && (g_a[k] == g_b[k])) k ++;
                printf("DIFF idx=%d sx=%d len=%d\n", k, sx, len);
                printf("  right: dir=%d y=%d x_start=%d frac=%d flatten=%d dx=%d dy=%d delta_y=%d\n",
                       (int)er.dsc.dir, (int)er.dsc.y, (int)er.dsc.x_start, (int)er.dsc.frac_x,
                       (int)er.p.flatten, (int)er.p.dx, (int)er.p.dy, (int)er.p.delta_y);
                printf("  left : dir=%d y=%d x_start=%d frac=%d flatten=%d dx=%d dy=%d delta_y=%d\n",
                       (int)el.dsc.dir, (int)el.dsc.y, (int)el.dsc.x_start, (int)el.dsc.frac_x,
                       (int)el.p.flatten, (int)el.p.dx, (int)el.p.dy, (int)el.p.delta_y);
            }
        }
    }

    printf("correctness: cases=%lld pixels=%lld diffs=%lld\n", cases, pixels, diffs);
    fflush(stdout);

    if (diffs != 0) {
        printf("NOT identical, skip timing\n");
        return 2;
    }

    /* 2) 速度：同一批用例，原版 vs 行 mask 版 */
    {
        double best_old = 1e30, best_new = 1e30;
        int rep;

        for (rep = 0; rep < 2; rep ++) {
            double t0, t1;
            long long n = 0;

            g_rng = g_seed;
            t0 = now_us(freq);
            while (n < NCASES) {
                n ++;
                gen_edge(&er, EDGE_HALFPLANE_DIR_RIGHT);
                gen_edge(&el, EDGE_HALFPLANE_DIR_LEFT);
                switch (rnd() % 100) {
                case 0: case 1: case 2: case 3: case 4: case 5: case 6: case 7: case 8: case 9:
                case 10: case 11: case 12: case 13: case 14: case 15: case 16: case 17: case 18: case 19:
                case 20: case 21: case 22: case 23: case 24: case 25: case 26: case 27: case 28: case 29:
                case 30: case 31: case 32: case 33: case 34: case 35: case 36: case 37: case 38: case 39:
                case 40: case 41: case 42: case 43: case 44: case 45: case 46: case 47: case 48: case 49:
                case 50: case 51: case 52: case 53: case 54: case 55: case 56: case 57: case 58: case 59:
                    len = 1 + rnd_range(600);
                    break;
                default:
                    len = 1 + rnd_range(2000);
                    break;
                }
                switch (rnd() % 10) {
                case 0: case 1: case 2: sx = er.dsc.x_start - rnd_range(40); break;
                case 3: case 4:    sx = el.dsc.x_start - rnd_range(40); break;
                case 5: case 6:    sx = (er.dsc.x_start + el.dsc.x_start) / 2 - len / 2; break;
                case 7: case 8:    sx = -2000 + rnd_range(5001); break;
                default:           sx = er.dsc.x_start - 500 + rnd_range(1001); break;
                }
                fill_mask_two_edges(g_a, sx, len, &er.dsc, &el.dsc);
                g_sink ^= g_a[0];
            }
            t1 = now_us(freq);
            if (t1 - t0 < best_old) best_old = t1 - t0;

            g_rng = g_seed;
            n = 0;
            t0 = now_us(freq);
            while (n < NCASES) {
                n ++;
                gen_edge(&er, EDGE_HALFPLANE_DIR_RIGHT);
                gen_edge(&el, EDGE_HALFPLANE_DIR_LEFT);
                switch (rnd() % 100) {
                case 0: case 1: case 2: case 3: case 4: case 5: case 6: case 7: case 8: case 9:
                case 10: case 11: case 12: case 13: case 14: case 15: case 16: case 17: case 18: case 19:
                case 20: case 21: case 22: case 23: case 24: case 25: case 26: case 27: case 28: case 29:
                case 30: case 31: case 32: case 33: case 34: case 35: case 36: case 37: case 38: case 39:
                case 40: case 41: case 42: case 43: case 44: case 45: case 46: case 47: case 48: case 49:
                case 50: case 51: case 52: case 53: case 54: case 55: case 56: case 57: case 58: case 59:
                    len = 1 + rnd_range(600);
                    break;
                default:
                    len = 1 + rnd_range(2000);
                    break;
                }
                switch (rnd() % 10) {
                case 0: case 1: case 2: sx = er.dsc.x_start - rnd_range(40); break;
                case 3: case 4:    sx = el.dsc.x_start - rnd_range(40); break;
                case 5: case 6:    sx = (er.dsc.x_start + el.dsc.x_start) / 2 - len / 2; break;
                case 7: case 8:    sx = -2000 + rnd_range(5001); break;
                default:           sx = er.dsc.x_start - 500 + rnd_range(1001); break;
                }
                fill_mask_two_edges_line(g_b, sx, len, &er.dsc, &el.dsc);
                g_sink ^= g_b[0];
            }
            t1 = now_us(freq);
            if (t1 - t0 < best_new) best_new = t1 - t0;
        }

        printf("timing(%lld cases, %lld px): old %.1f us (%.3f ns/px) | new %.1f us (%.3f ns/px) | speedup %.2fx\n",
               cases, pixels,
               best_old, best_old * 1000.0 / (double)pixels,
               best_new, best_new * 1000.0 / (double)pixels,
               best_old / best_new);
    }

    return (diffs == 0) ? 0 : 2;
}
