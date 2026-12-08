/* 行 mask vs 单点 mask 的逐像素一致性与速度对比（大规模压力测试）
 * 1) 数千万组参数，逐字节比较两种生成结果
 *    覆盖：越过 surf 左右/上下边界、y 越过 edge 端点范围、负坐标、大坐标、
 *          极陡/极缓/水平边、x0 远离边（整行常量）、超长行
 * 2) 完全一致后，再用同一批参数比较生成耗时 */
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <windows.h>

#include "ipgui_core.h"
#include "ipgui_edge_halfplane_mask.h"

#define MAXLEN      4096
#define NCASES 20000000LL

static u8_t  g_a[MAXLEN];
static u8_t  g_b[MAXLEN];
static volatile uint32_t g_sink;

static const uint32_t g_seed = 0x9e3779b9u;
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
} ctx_t;

/* 生成一组随机用例；返回 0 表示有效 */
static int make_case(ctx_t * c, ipgui_coord_t * out_x0, ipgui_coord_t * out_len)
{
    int x1, y1, x2, y2, y, dir, x0, len;
    int ymin, ymax;
    int adx, ady, flatten;
    int cat = (int)(rnd() % 100);

    /* 端点坐标 */
    if (cat < 60) {
        /* 常规 */
        x1 = rnd_range(8001) - 4000;  x2 = rnd_range(8001) - 4000;
        y1 = rnd_range(1601) - 400;   y2 = rnd_range(1601) - 400;
    } else if (cat < 75) {
        /* 陡边（用于测试 y 越过 edge 端点范围） */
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
    if ((x1 == x2) && (y1 == y2)) return -1;

    adx = (x2 > x1) ? (x2 - x1) : (x1 - x2);
    ady = (y2 > y1) ? (y2 - y1) : (y1 - y2);
    flatten = (adx >= ady);

    ymin = (y1 < y2) ? y1 : y2;
    ymax = (y1 > y2) ? y1 : y2;

    /* y 选择：缓边必须靠近边（否则 x_start 漂移过大），陡边可以远离 */
    if (flatten) {
        y = ymin - 10 + rnd_range(ymax - ymin + 21);
    } else {
        switch (rnd() % 100) {
        case 0: case 1: case 2: case 3: case 4: case 5: case 6: case 7: case 8: case 9:
        case 10: case 11: case 12: case 13: case 14: case 15: case 16: case 17: case 18: case 19:
        case 20: case 21: case 22: case 23: case 24: case 25: case 26: case 27: case 28: case 29:
        case 30: case 31: case 32: case 33: case 34: case 35: case 36: case 37: case 38: case 39:
        case 40: case 41: case 42: case 43: case 44: case 45: case 46: case 47: case 48: case 49:
            /* 边内 */
            y = ymin + rnd_range(ymax - ymin + 1);
            break;
        case 50: case 51: case 52: case 53: case 54:
        case 55: case 56: case 57: case 58: case 59:
        case 60: case 61: case 62: case 63: case 64:
        case 65: case 66: case 67: case 68: case 69:
            /* 越过 edge 上下端点范围 */
            y = ymin - 1500 + rnd_range(ymax - ymin + 3001);
            break;
        default:
            /* 大范围随机 y */
            y = rnd_range(6001) - 3000;
            break;
        }
    }

    {
        ipgui_edge_param_t p = ipgui_edge_param_init(
            (ipgui_edge_coord_t)x1 * 64, (ipgui_edge_coord_t)y1 * 64,
            (ipgui_edge_coord_t)x2 * 64, (ipgui_edge_coord_t)y2 * 64);

        dir = (int)(rnd() & 1);
        c->p = p;
        ipgui_gen_edge_halfplane_mask_dsc(&c->dsc, (edge_halfplane_dir_t)dir, &c->p, y);
    }

    /* 行长度 */
    switch (rnd() % 100) {
    case 0: case 1: case 2: case 3: case 4: case 5: case 6: case 7: case 8: case 9:
    case 10: case 11: case 12: case 13: case 14: case 15: case 16: case 17: case 18: case 19:
    case 20: case 21: case 22: case 23: case 24: case 25: case 26: case 27: case 28: case 29:
    case 30: case 31: case 32: case 33: case 34: case 35: case 36: case 37: case 38: case 39:
    case 40: case 41: case 42: case 43: case 44: case 45: case 46: case 47: case 48: case 49:
    case 50: case 51: case 52: case 53: case 54: case 55: case 56: case 57: case 58: case 59:
        len = 1 + rnd_range(600);
        break;
    case 60: case 61: case 62: case 63: case 64: case 65: case 66: case 67: case 68: case 69:
    case 70: case 71: case 72: case 73: case 74: case 75: case 76: case 77: case 78: case 79:
    case 80: case 81: case 82: case 83: case 84: case 85: case 86: case 87: case 88: case 89:
        len = 1 + rnd_range(2000);
        break;
    default:
        len = 1 + rnd_range(4000);
        break;
    }

    /* 行起点：覆盖越过 surf 左右边界、远离 edge、正常居中 */
    switch (rnd() % 10) {
    case 0: case 1: case 2: case 3: case 4:
        x0 = c->dsc.x_start - len / 2 + rnd_range(21) - 10;
        break;
    case 5: case 6:
        x0 = -8000 + rnd_range(16001);          /* 横穿 surf（0..799）左右边界 */
        break;
    case 7:
        x0 = c->dsc.x_start - 20000 + rnd_range(40001); /* 远离 edge，整行常量 */
        break;
    case 8:
        x0 = 600 + rnd_range(800);              /* 右侧完全出界 */
        break;
    default:
        x0 = -800 + rnd_range(600);             /* 左侧负坐标 */
        break;
    }

    *out_x0  = x0;
    *out_len = len;
    return 0;
}

static double now_us(LARGE_INTEGER freq)
{
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return (double)t.QuadPart * 1000000.0 / (double)freq.QuadPart;
}

int main(void)
{
    ctx_t c;
    LARGE_INTEGER freq;
    long long cases = 0, pixels = 0, diffs = 0, attempts = 0;
    int i;

    QueryPerformanceFrequency(&freq);

    /* 1) 正确性 */
    g_rng = g_seed;
    while ((cases < NCASES) && (attempts < NCASES * 2LL)) {
        ipgui_coord_t x0, len;
        attempts ++;
        if (make_case(&c, &x0, &len) != 0) continue;
        cases ++;
        pixels += len;

        for (i = 0; i < len; i ++) {
            g_a[i] = ipgui_edge_halfplane_mask(&c.dsc, x0 + i);
        }
        ipgui_get_line_mask(&c.dsc, x0, len, g_b);

        if (memcmp(g_a, g_b, (size_t)len) != 0) {
            diffs ++;
            if (diffs <= 10) {
                int k = 0;
                while ((k < len) && (g_a[k] == g_b[k])) k ++;
                printf("DIFF idx=%d dir=%d y=%d x0=%d len=%d x_start=%d frac=%d flatten=%d dx=%d dy=%d delta_y=%d corr_idx=%d\n",
                       k, (int)c.dsc.dir, (int)c.dsc.y, (int)x0, (int)len,
                       (int)c.dsc.x_start, (int)c.dsc.frac_x,
                       (int)c.p.flatten, (int)c.p.dx, (int)c.p.dy,
                       (int)c.p.delta_y, (int)c.p.correction_frac_index);
            }
        }
    }
    printf("correctness: cases=%lld pixels=%lld diffs=%lld\n", cases, pixels, diffs);
    fflush(stdout);

    if (diffs != 0) {
        printf("NOT identical, skip timing\n");
        return 2;
    }

    /* 2) 速度：同一批用例，逐点 vs 行 mask */
    {
        double best_pt = 1e30, best_row = 1e30;
        int rep;

        for (rep = 0; rep < 2; rep ++) {
            double t0, t1;
            long long n = 0;

            g_rng = g_seed;
            t0 = now_us(freq);
            while (n < NCASES) {
                ipgui_coord_t x0, len;
                if (make_case(&c, &x0, &len) != 0) continue;
                n ++;
                for (i = 0; i < len; i ++) {
                    g_a[i] = ipgui_edge_halfplane_mask(&c.dsc, x0 + i);
                }
                g_sink ^= g_a[0];
            }
            t1 = now_us(freq);
            if (t1 - t0 < best_pt) best_pt = t1 - t0;

            g_rng = g_seed;
            n = 0;
            t0 = now_us(freq);
            while (n < NCASES) {
                ipgui_coord_t x0, len;
                if (make_case(&c, &x0, &len) != 0) continue;
                n ++;
                ipgui_get_line_mask(&c.dsc, x0, len, g_b);
                g_sink ^= g_b[0];
            }
            t1 = now_us(freq);
            if (t1 - t0 < best_row) best_row = t1 - t0;
        }

        printf("timing(%lld cases, %lld px): per-point %.1f us (%.3f ns/px) | row %.1f us (%.3f ns/px) | speedup %.2fx\n",
               cases, pixels,
               best_pt, best_pt * 1000.0 / (double)pixels,
               best_row, best_row * 1000.0 / (double)pixels,
               best_pt / best_row);
    }

    /* 3) 典型行的定点对比 */
    {
        struct {
            const char * name;
            int x1, y1, x2, y2;
            int y, x0, len;
        } cases_tab[] = {
            { "steep  row(600px)", 0, 0, 5, 1000, 500, -300, 600 },
            { "flat   row(600px)", 0, 0, 1000, 5, 2, -300, 600 },
            { "left-const row",    0, 0, 100, 200, 100, -300, 600 },
        };
        int ci;

        for (ci = 0; ci < 3; ci ++) {
            ipgui_edge_param_t p = ipgui_edge_param_init(
                (ipgui_edge_coord_t)cases_tab[ci].x1 * 64, (ipgui_edge_coord_t)cases_tab[ci].y1 * 64,
                (ipgui_edge_coord_t)cases_tab[ci].x2 * 64, (ipgui_edge_coord_t)cases_tab[ci].y2 * 64);
            ipgui_edge_halfplane_mask_dsc_t dsc;
            double best_pt = 1e30, best_row = 1e30;
            int rep, k;

            ipgui_gen_edge_halfplane_mask_dsc(&dsc, EDGE_HALFPLANE_DIR_LEFT, &p, cases_tab[ci].y);

            for (rep = 0; rep < 5; rep ++) {
                double t0, t1;
                t0 = now_us(freq);
                for (k = 0; k < 200000; k ++) {
                    for (i = 0; i < cases_tab[ci].len; i ++) {
                        g_a[i] = ipgui_edge_halfplane_mask(&dsc, cases_tab[ci].x0 + i);
                    }
                    g_sink ^= g_a[0];
                }
                t1 = now_us(freq);
                if (t1 - t0 < best_pt) best_pt = t1 - t0;

                t0 = now_us(freq);
                for (k = 0; k < 200000; k ++) {
                    ipgui_get_line_mask(&dsc, cases_tab[ci].x0, cases_tab[ci].len, g_b);
                    g_sink ^= g_b[0];
                }
                t1 = now_us(freq);
                if (t1 - t0 < best_row) best_row = t1 - t0;
            }

            printf("%-18s per-point %7.1f us | row %7.1f us | %.2fx\n",
                   cases_tab[ci].name, best_pt, best_row, best_pt / best_row);
        }
    }

    return (diffs == 0) ? 0 : 2;
}
