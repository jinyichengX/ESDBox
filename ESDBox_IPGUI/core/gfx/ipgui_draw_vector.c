/*
 * 矢量轮廓填充光栅化器
 *
 * 覆盖率计算采用 FreeType ftgrays 的 cell 精确覆盖率思路，按 IPGUI 的 26.6 坐标、
 * mask + ipgui_blend 管线、静态 cell 池和小堆约束重写：
 * 1. 轮廓分解为线段/二次贝塞尔/三次贝塞尔；内部坐标精度（IPGUI_PIXEL_BITS=6）、
 *    曲线细分层数和拆分公式均与 PIXEL_BITS=6 的 ftgrays 保持一致
 *    （二次按初始二阶差分定层数，三次按平坦度自适应），保证覆盖率逐像素一致；
 *    全程 32 位整数运算，不依赖 64 位乘法和浮点；
 * 2. 线段按扫描线 cell 累加覆盖高度与左侧面积，扫描线按填充规则换算 8bit 覆盖率写 mask；
 * 3. cell 池固定大小，可通过 IPGUI_VECTOR_CELL_POOL_SIZE 配置；池满时按 x 二分当前 y 带重绘，
 *    不做动态内存申请；
 * 4. mask 用 ipgui_mask_buf_acquire 申请，申请高度不足时按行分片绘制并复用同一块 mask。
 */

#include "ipgui_draw_vector.h"
#include "ipgui_conf.h"
#include "ipgui_debug.h"
#include "ipgui_memory.h"
#include "ipgui_mask_buf.h"

#if IPGUI_VECTOR_CELL_POOL_SIZE < 512
#error "IPGUI_VECTOR_CELL_POOL_SIZE must be >= 512 bytes"
#endif

#define IPGUI_VECTOR_ONE_PIXEL    (1 << IPGUI_PIXEL_BITS)
#define IPGUI_VECTOR_TRUNC(x)     ((s32_t)((x) >> IPGUI_PIXEL_BITS))
#define IPGUI_VECTOR_FRACT(x)     ((s32_t)((x) & (IPGUI_VECTOR_ONE_PIXEL - 1)))
#define IPGUI_VECTOR_BEZIER_DEPTH 16

typedef struct {
    ipgui_scoord_t xs, ys;   /* start point     */
    ipgui_scoord_t xc, yc;   /* control point   */
    ipgui_scoord_t xe, ye;   /* end point       */
} ipgui_conic_t;

typedef struct {
    ipgui_scoord_t xs, ys;   /* start point     */
    ipgui_scoord_t xc1, yc1; /* control point 1 */
    ipgui_scoord_t xc2, yc2; /* control point 2 */
    ipgui_scoord_t xe, ye;   /* end point       */
} ipgui_cubic_t;

/* 二次曲线细分：左半段从 start 到中点，右半段从中点到 end */
__IPGUI_STATIC__ void ipgui_split_conic(
    const ipgui_conic_t * base,
    ipgui_conic_t       * seg1,
    ipgui_conic_t       * seg2)
{
    ipgui_scoord_t p0x = base->xs, p0y = base->ys;
    ipgui_scoord_t p1x = base->xc, p1y = base->yc;
    ipgui_scoord_t p2x = base->xe, p2y = base->ye;
    ipgui_scoord_t ax, ay; /* P0 + P1 */
    ipgui_scoord_t bx, by; /* P1 + P2 */
    ipgui_scoord_t mx, my; /* 分割点 P(0.5) */

    ax = p0x + p1x;
    ay = p0y + p1y;
    bx = p1x + p2x;
    by = p1y + p2y;

    mx = (ax + bx) >> 2;
    my = (ay + by) >> 2;

    /* 前半段: P0 -> (P0+P1)/2 -> P(0.5) */
    seg1->xs = p0x;
    seg1->ys = p0y;
    seg1->xc = ax >> 1;
    seg1->yc = ay >> 1;
    seg1->xe = mx;
    seg1->ye = my;

    /* 后半段: P(0.5) -> (P1+P2)/2 -> P2 */
    seg2->xs = mx;
    seg2->ys = my;
    seg2->xc = bx >> 1;
    seg2->yc = by >> 1;
    seg2->xe = p2x;
    seg2->ye = p2y;
}

/* 三次曲线细分：de Casteljau 取 t = 0.5，
 * 与大整数一次性移位保持与 ftgrays gray_split_cubic 逐位一致 */
__IPGUI_STATIC__ void ipgui_split_cubic(
    const ipgui_cubic_t * base,
    ipgui_cubic_t       * seg1,
    ipgui_cubic_t       * seg2)
{
    ipgui_scoord_t ax, bx, cx;
    ipgui_scoord_t ay, by, cy;
    ipgui_scoord_t p01x, p01y, p23x, p23y;
    ipgui_scoord_t p012x, p012y, p123x, p123y;
    ipgui_scoord_t mx, my;

    /* X 轴 */
    ax = base->xe + base->xc2;
    bx = base->xc2 + base->xc1;
    cx = base->xc1 + base->xs;

    p01x = cx >> 1;
    p23x = ax >> 1;
    ax += bx;
    cx += bx;
    p012x = cx >> 2;
    p123x = ax >> 2;
    mx = (ax + cx) >> 3;

    /* Y 轴 */
    ay = base->ye + base->yc2;
    by = base->yc2 + base->yc1;
    cy = base->yc1 + base->ys;

    p01y = cy >> 1;
    p23y = ay >> 1;
    ay += by;
    cy += by;
    p012y = cy >> 2;
    p123y = ay >> 2;
    my = (ay + cy) >> 3;

    seg1->xs  = base->xs;
    seg1->ys  = base->ys;
    seg1->xc1 = p01x;
    seg1->yc1 = p01y;
    seg1->xc2 = p012x;
    seg1->yc2 = p012y;
    seg1->xe  = mx;
    seg1->ye  = my;

    seg2->xs  = mx;
    seg2->ys  = my;
    seg2->xc1 = p123x;
    seg2->yc1 = p123y;
    seg2->xc2 = p23x;
    seg2->yc2 = p23y;
    seg2->xe  = base->xe;
    seg2->ye  = base->ye;
}

typedef struct {
    ipgui_coord_t x;    /* 整数像素列 */
    s32_t         cover;/* 累计覆盖高度 */
    s32_t         area; /* 当前 cell 的左侧面积 */
    s32_t         next; /* 同一行下一个 cell 在池中的下标 */
} ipgui_vector_cell_t;

#define IPGUI_VECTOR_CELL_NUM \
    (IPGUI_VECTOR_CELL_POOL_SIZE / sizeof(ipgui_vector_cell_t))
#define IPGUI_VECTOR_YCEL_ROWS \
    ((((IPGUI_VECTOR_CELL_NUM) / 8U) > 0U) ? ((IPGUI_VECTOR_CELL_NUM) / 8U) : 1U)

/* 光栅化器不可重入，静态池用于避免在大栈/小堆 MCU 上反复申请释放 */
static ipgui_vector_cell_t g_vector_cell_pool[IPGUI_VECTOR_CELL_NUM];

typedef struct {
    ipgui_coord_t min_ex, max_ex;   /* 当前 x 带，max_ex 为开区间上界 */
    ipgui_coord_t min_ey, max_ey;   /* 当前 y 带，max_ey 为开区间上界 */
    ipgui_coord_t count_ey;

    s32_t *       ycells;           /* 每行 cell 链表头，值为 cell 池下标 */
    s32_t         cell_free;
    s32_t         cell_null;
    ipgui_vector_cell_t * cell_ptr; /* 当前正在累加的 cell */

    ipgui_scoord_t x, y;            /* 上一个点，26.6 内部坐标 */

    u8_t *        mask;             /* 目标 mask，行优先 */
    ipgui_coord_t mask_stride;
    ipgui_coord_t x_origin;
    ipgui_coord_t y_origin;

    ipgui_fill_rule_t fill_rule;
    s32_t             overflow;     /* 1: cell 池溢出，当前 x 带需要二分重绘 */
} ipgui_vector_ras_t;

#define IPGUI_VECTOR_DIV_MOD(type, dividend, divisor, quotient, remainder) \
    do { \
        (quotient)  = (type)((dividend) / (divisor)); \
        (remainder) = (type)((dividend) % (divisor)); \
        if ((remainder) < 0) { \
            (quotient) --; \
            (remainder) += (type)(divisor); \
        } \
    } while (0)

#define IPGUI_VECTOR_INTEGRATE(ras, a, b) \
    do { \
        ipgui_vector_cell_t * _cell = (ras)->cell_ptr; \
        s32_t _a = (s32_t)(a); \
        s32_t _b = (s32_t)(b); \
        _cell->cover = (s32_t)((u32_t)_cell->cover + (u32_t)_a); \
        _cell->area  = (s32_t)((u32_t)_cell->area + ((u32_t)_a * (u32_t)_b)); \
    } while (0)

/* 把当前 cell 定位到 (ex, ey)，越界的像素行/列统一落入 dumpster null cell */
__IPGUI_STATIC__ void vector_set_cell(
    ipgui_vector_ras_t * ras,
    ipgui_coord_t        ex,
    ipgui_coord_t        ey)
{
    ipgui_coord_t ey_index = ey - ras->min_ey;

    if (ras->overflow) {
        ras->cell_ptr = &g_vector_cell_pool[ras->cell_null];
        return;
    }

    if (ey_index < 0 || ey_index >= ras->count_ey || ex >= ras->max_ex) {
        ras->cell_ptr = &g_vector_cell_pool[ras->cell_null];
        return;
    }

    if (ex < ras->min_ex - 1)
        ex = ras->min_ex - 1;

    {
        s32_t * pcell = &ras->ycells[ey_index];
        s32_t   idx;
        ipgui_vector_cell_t * cell;

        for (;;) {
            idx  = *pcell;
            cell = &g_vector_cell_pool[idx];
            if (cell->x > ex)
                break;
            if (cell->x == ex) {
                ras->cell_ptr = cell;
                return;
            }
            pcell = &cell->next;
        }

        /* 插入新 cell */
        if (ras->cell_free >= ras->cell_null) {
            ras->overflow = 1;
            ras->cell_ptr = &g_vector_cell_pool[ras->cell_null];
            return;
        }

        idx  = ras->cell_free ++;
        cell = &g_vector_cell_pool[idx];
        cell->x     = ex;
        cell->cover = 0;
        cell->area  = 0;
        cell->next  = *pcell;
        *pcell      = idx;
        ras->cell_ptr = cell;
    }
}

/* 单个扫描线内，一条斜线经过若干 cell 时的覆盖累加 */
__IPGUI_STATIC__ void vector_render_scanline(
    ipgui_vector_ras_t * ras,
    ipgui_coord_t        ey,
    ipgui_scoord_t       x1,
    ipgui_coord_t        y1,
    ipgui_scoord_t       x2,
    ipgui_coord_t        y2)
{
    ipgui_coord_t ex1, ex2, fx1, fx2, first = 0, dy, delta, mod;
    ipgui_scoord_t p, dx;
    s32_t incr;

    ex1 = IPGUI_VECTOR_TRUNC(x1);
    ex2 = IPGUI_VECTOR_TRUNC(x2);

    if (y1 == y2) {
        vector_set_cell(ras, ex2, ey);
        return;
    }

    fx1 = IPGUI_VECTOR_FRACT(x1);
    fx2 = IPGUI_VECTOR_FRACT(x2);

    if (ex1 == ex2)
        goto End;

    dx = x2 - x1;
    dy = y2 - y1;

    if (dx > 0) {
        p     = (IPGUI_VECTOR_ONE_PIXEL - fx1) * dy;
        first = IPGUI_VECTOR_ONE_PIXEL;
        incr  = 1;
    } else {
        p     = fx1 * dy;
        first = 0;
        incr  = -1;
        dx    = -dx;
    }

    IPGUI_VECTOR_DIV_MOD(ipgui_coord_t, p, dx, delta, mod);

    IPGUI_VECTOR_INTEGRATE(ras, delta, fx1 + first);
    y1  += delta;
    ex1 += incr;
    vector_set_cell(ras, ex1, ey);
    if (ras->overflow) return;

    if (ex1 != ex2) {
        ipgui_coord_t lift, rem;

        p = IPGUI_VECTOR_ONE_PIXEL * dy;
        IPGUI_VECTOR_DIV_MOD(ipgui_coord_t, p, dx, lift, rem);

        do {
            delta = lift;
            mod  += rem;
            if (mod >= dx) {
                mod -= dx;
                delta ++;
            }

            IPGUI_VECTOR_INTEGRATE(ras, delta, IPGUI_VECTOR_ONE_PIXEL);
            y1  += delta;
            ex1 += incr;
            vector_set_cell(ras, ex1, ey);
            if (ras->overflow) return;
        } while (ex1 != ex2);
    }

    fx1 = IPGUI_VECTOR_ONE_PIXEL - first;

End:
    IPGUI_VECTOR_INTEGRATE(ras, y2 - y1, fx1 + fx2);
}

/* 一条直线按 y 跨越的扫描线逐段累加 */
__IPGUI_STATIC__ void vector_render_line(
    ipgui_vector_ras_t * ras,
    ipgui_scoord_t       to_x,
    ipgui_scoord_t       to_y)
{
    ipgui_coord_t ey1, ey2, fy1, fy2, first = 0, delta, mod;
    ipgui_scoord_t p, dx, dy, x, x2;
    s32_t incr;

    if (ras->overflow) {
        ras->x = to_x;
        ras->y = to_y;
        return;
    }

    ey1 = IPGUI_VECTOR_TRUNC(ras->y);
    ey2 = IPGUI_VECTOR_TRUNC(to_y);

    /* 整条线在当前 y 带之外 */
    if ((ey1 >= ras->max_ey && ey2 >= ras->max_ey) ||
        (ey1 <  ras->min_ey && ey2 <  ras->min_ey))
        goto End;

    fy1 = IPGUI_VECTOR_FRACT(ras->y);
    fy2 = IPGUI_VECTOR_FRACT(to_y);

    if (ey1 == ey2) {
        vector_render_scanline(ras, ey1, ras->x, fy1, to_x, fy2);
        goto End;
    }

    dx = to_x - ras->x;
    dy = to_y - ras->y;

    /* 垂直线单独处理，避免走斜线除法 */
    if (dx == 0) {
        ipgui_coord_t ex     = IPGUI_VECTOR_TRUNC(ras->x);
        ipgui_coord_t two_fx = IPGUI_VECTOR_FRACT(ras->x) << 1;

        if (dy > 0) {
            first = IPGUI_VECTOR_ONE_PIXEL;
            incr  = 1;
        } else {
            first = 0;
            incr  = -1;
        }

        delta = first - fy1;
        IPGUI_VECTOR_INTEGRATE(ras, delta, two_fx);
        ey1 += incr;
        vector_set_cell(ras, ex, ey1);
        if (ras->overflow) goto End;

        delta = first + first - IPGUI_VECTOR_ONE_PIXEL;
        while (ey1 != ey2) {
            IPGUI_VECTOR_INTEGRATE(ras, delta, two_fx);
            ey1 += incr;
            vector_set_cell(ras, ex, ey1);
            if (ras->overflow) goto End;
        }
        delta = fy2 - IPGUI_VECTOR_ONE_PIXEL + first;
        IPGUI_VECTOR_INTEGRATE(ras, delta, two_fx);
        goto End;
    }

    if (dy > 0) {
        p     = (IPGUI_VECTOR_ONE_PIXEL - fy1) * dx;
        first = IPGUI_VECTOR_ONE_PIXEL;
        incr  = 1;
    } else {
        p     = fy1 * dx;
        first = 0;
        incr  = -1;
        dy    = -dy;
    }

    IPGUI_VECTOR_DIV_MOD(ipgui_coord_t, p, dy, delta, mod);

    x = ras->x + delta;
    vector_render_scanline(ras, ey1, ras->x, fy1, x, first);
    if (ras->overflow) goto End;

    ey1 += incr;
    vector_set_cell(ras, IPGUI_VECTOR_TRUNC(x), ey1);
    if (ras->overflow) goto End;

    if (ey1 != ey2) {
        ipgui_coord_t lift, rem;

        p = IPGUI_VECTOR_ONE_PIXEL * dx;
        IPGUI_VECTOR_DIV_MOD(ipgui_coord_t, p, dy, lift, rem);

        do {
            delta = lift;
            mod  += rem;
            if (mod >= dy) {
                mod -= dy;
                delta ++;
            }

            x2 = x + delta;
            vector_render_scanline(ras, ey1,
                                   x, IPGUI_VECTOR_ONE_PIXEL - first,
                                   x2, first);
            if (ras->overflow) goto End;
            x = x2;

            ey1 += incr;
            vector_set_cell(ras, IPGUI_VECTOR_TRUNC(x), ey1);
            if (ras->overflow) goto End;
        } while (ey1 != ey2);
    }

    vector_render_scanline(ras, ey1,
                           x, IPGUI_VECTOR_ONE_PIXEL - first,
                           to_x, fy2);

End:
    ras->x = to_x;
    ras->y = to_y;
}

typedef struct {
    ipgui_conic_t curve;
    s32_t         level;
} ipgui_conic_stack_item_t;

/* 二次贝塞尔细分：细分层数与 ftgrays 一样由初始二阶差分算出，整棵子树统一细分 */
__IPGUI_STATIC__ void vector_render_conic(
    ipgui_vector_ras_t   * ras,
    const ipgui_spoint_t * control,
    const ipgui_spoint_t * to)
{
    ipgui_conic_stack_item_t stack[IPGUI_VECTOR_BEZIER_DEPTH];
    ipgui_conic_t cur;
    s32_t         stack_n = 0;
    s32_t         level = 0;
    ipgui_scoord_t to_x = to->x;
    ipgui_scoord_t to_y = to->y;

    cur.xs = ras->x;      cur.ys = ras->y;
    cur.xc = control->x;  cur.yc = control->y;
    cur.xe = to_x;        cur.ye = to_y;

    if (ras->overflow) {
        ras->x = to_x;
        ras->y = to_y;
        return;
    }

    /* 整条曲线在当前 y 带之外则直接跳过 */
    {
        ipgui_coord_t y0 = IPGUI_VECTOR_TRUNC(cur.ys);
        ipgui_coord_t y1 = IPGUI_VECTOR_TRUNC(cur.yc);
        ipgui_coord_t y2 = IPGUI_VECTOR_TRUNC(cur.ye);
        if ((y0 >= ras->max_ey && y1 >= ras->max_ey && y2 >= ras->max_ey) ||
            (y0 <  ras->min_ey && y1 <  ras->min_ey && y2 <  ras->min_ey)) {
            ras->x = cur.xe;
            ras->y = cur.ye;
            return;
        }
    }

    {
        ipgui_scoord_t dx = IPGUI_ABS(cur.xs + cur.xe - cur.xc * 2);
        ipgui_scoord_t dy = IPGUI_ABS(cur.ys + cur.ye - cur.yc * 2);
        if (dx < dy) dx = dy;

        /* 每次二分偏差缩小 4 倍，层数计算与 ftgrays 完全一致 */
        while (dx > (IPGUI_VECTOR_ONE_PIXEL / 4)) {
            dx >>= 2;
            level ++;
        }
        if (level > IPGUI_VECTOR_BEZIER_DEPTH)
            level = IPGUI_VECTOR_BEZIER_DEPTH;
    }

    for (;;) {
        if (level == 0) {
            vector_render_line(ras, cur.xe, cur.ye);
            if (ras->overflow) return;
            if (stack_n == 0) break;
            stack_n --;
            cur   = stack[stack_n].curve;
            level = stack[stack_n].level;
            continue;
        }

        {
            ipgui_conic_t left, right;
            ipgui_split_conic(&cur, &left, &right);
            stack[stack_n].curve = right;
            stack[stack_n].level = level - 1;
            stack_n ++;
            cur = left;
            level --;
        }
    }
}

/* 三次贝塞尔自适应细分 */
__IPGUI_STATIC__ void vector_render_cubic(
    ipgui_vector_ras_t   * ras,
    const ipgui_spoint_t * control1,
    const ipgui_spoint_t * control2,
    const ipgui_spoint_t * to)
{
    ipgui_cubic_t stack[IPGUI_VECTOR_BEZIER_DEPTH];
    ipgui_cubic_t cur;
    s32_t         depth = 0;
    ipgui_scoord_t to_x = to->x;
    ipgui_scoord_t to_y = to->y;

    cur.xs  = ras->x;          cur.ys  = ras->y;
    cur.xc1 = control1->x;     cur.yc1 = control1->y;
    cur.xc2 = control2->x;     cur.yc2 = control2->y;
    cur.xe  = to_x;            cur.ye  = to_y;

    if (ras->overflow) {
        ras->x = to_x;
        ras->y = to_y;
        return;
    }

    {
        ipgui_coord_t y0 = IPGUI_VECTOR_TRUNC(cur.ys);
        ipgui_coord_t y1 = IPGUI_VECTOR_TRUNC(cur.yc1);
        ipgui_coord_t y2 = IPGUI_VECTOR_TRUNC(cur.yc2);
        ipgui_coord_t y3 = IPGUI_VECTOR_TRUNC(cur.ye);
        if ((y0 >= ras->max_ey && y1 >= ras->max_ey &&
             y2 >= ras->max_ey && y3 >= ras->max_ey) ||
            (y0 <  ras->min_ey && y1 <  ras->min_ey &&
             y2 <  ras->min_ey && y3 <  ras->min_ey)) {
            ras->x = cur.xe;
            ras->y = cur.ye;
            return;
        }
    }

    for (;;) {
        /* 两组控制点到弦三分点的偏移，均小于半个子像素则认为足够平坦 */
        ipgui_scoord_t d1x = IPGUI_ABS(cur.xe * 2 - cur.xc2 * 3 + cur.xs);
        ipgui_scoord_t d1y = IPGUI_ABS(cur.ye * 2 - cur.yc2 * 3 + cur.ys);
        ipgui_scoord_t d2x = IPGUI_ABS(cur.xe - cur.xc1 * 3 + cur.xs * 2);
        ipgui_scoord_t d2y = IPGUI_ABS(cur.ye - cur.yc1 * 3 + cur.ys * 2);
        ipgui_scoord_t tol = IPGUI_VECTOR_ONE_PIXEL / 2;

        if ((d1x <= tol && d1y <= tol &&
             d2x <= tol && d2y <= tol) ||
            depth >= IPGUI_VECTOR_BEZIER_DEPTH) {
            vector_render_line(ras, cur.xe, cur.ye);
            if (ras->overflow) return;
            if (depth == 0) break;
            cur = stack[-- depth];
            continue;
        }

        {
            ipgui_cubic_t left, right;
            ipgui_split_cubic(&cur, &left, &right);
            stack[depth ++] = right;
            cur = left;
        }
    }
}

__IPGUI_STATIC__ void vector_move_to(
    ipgui_vector_ras_t   * ras,
    const ipgui_spoint_t * to)
{
    ras->x = to->x;
    ras->y = to->y;
    vector_set_cell(ras, IPGUI_VECTOR_TRUNC(ras->x), IPGUI_VECTOR_TRUNC(ras->y));
}

__IPGUI_STATIC__ void vector_line_to(
    ipgui_vector_ras_t   * ras,
    const ipgui_spoint_t * to)
{
    vector_render_line(ras, to->x, to->y);
}

__IPGUI_STATIC__ void vector_conic_to(
    ipgui_vector_ras_t   * ras,
    const ipgui_spoint_t * control,
    const ipgui_spoint_t * to)
{
    vector_render_conic(ras, control, to);
}

__IPGUI_STATIC__ void vector_cubic_to(
    ipgui_vector_ras_t   * ras,
    const ipgui_spoint_t * control1,
    const ipgui_spoint_t * control2,
    const ipgui_spoint_t * to)
{
    vector_render_cubic(ras, control1, control2, to);
}

/* 把轮廓按 contour 逐个分解成线段/贝塞尔并送入扫描转换 */
__IPGUI_STATIC__ ipgui_err_t vector_decompose(
    ipgui_vector_ras_t    * ras,
    const ipgui_outline_t * outline)
{
    const ipgui_spoint_t * pts  = outline->points;
    const u16_t          * ends = outline->contours;
    const u8_t           * tags = outline->point_tags;
    s32_t last = -1;

    for (u16_t n = 0; n < outline->contour_num; n ++) {
        s32_t first = last + 1;
        s32_t end   = (s32_t)ends[n];
        ipgui_spoint_t v_start, v_last;
        s32_t limit, point;
        u8_t  tag;
        u8_t  implicit_close = 0;

        if (end < first || end >= (s32_t)outline->point_num)
            return IPGUI_ERR_PARAM;
        last = end;

        v_start = pts[first];
        v_last  = pts[end];
        limit   = end;
        point   = first;
        tag     = tags[first];

        if (tag == IPGUI_POINT_TAG_CUBIC || tag == IPGUI_POINT_TAG_OFF)
            return IPGUI_ERR_PARAM;

        if (tag == IPGUI_POINT_TAG_CONIC) {
            u8_t last_tag = tags[end];

            if (last_tag == IPGUI_POINT_TAG_ON) {
                v_start = v_last;
                limit --;
            } else if (last_tag == IPGUI_POINT_TAG_CONIC) {
                ipgui_spoint_t mid;
                mid.x = (v_start.x + v_last.x) / 2;
                mid.y = (v_start.y + v_last.y) / 2;
                v_start = mid;
                v_last  = v_start;
            } else {
                return IPGUI_ERR_PARAM;
            }
            point = first - 1;
        }

        vector_move_to(ras, &v_start);
        if (ras->overflow) return IPGUI_ERR_OVERFLOW;

        while (point < limit) {
            point ++;
            tag = tags[point];

            switch (tag) {
            case IPGUI_POINT_TAG_ON:
                vector_line_to(ras, &pts[point]);
                if (ras->overflow) return IPGUI_ERR_OVERFLOW;
                break;

            case IPGUI_POINT_TAG_CONIC: {
                ipgui_spoint_t v_control = pts[point];

                for (;;) {
                    if (point < limit) {
                        point ++;
                        tag = tags[point];

                        if (tag == IPGUI_POINT_TAG_ON) {
                            vector_conic_to(ras, &v_control, &pts[point]);
                            if (ras->overflow) return IPGUI_ERR_OVERFLOW;
                            break;
                        }

                        if (tag != IPGUI_POINT_TAG_CONIC)
                            return IPGUI_ERR_PARAM;

                        {
                            ipgui_spoint_t mid;
                            mid.x = (v_control.x + pts[point].x) / 2;
                            mid.y = (v_control.y + pts[point].y) / 2;
                            vector_conic_to(ras, &v_control, &mid);
                            if (ras->overflow) return IPGUI_ERR_OVERFLOW;
                        }
                        v_control = pts[point];
                    } else {
                        vector_conic_to(ras, &v_control, &v_start);
                        if (ras->overflow) return IPGUI_ERR_OVERFLOW;
                        implicit_close = 1;
                        point = limit;
                        break;
                    }
                }
                break;
            }

            case IPGUI_POINT_TAG_CUBIC: {
                ipgui_spoint_t c1, c2;

                if (point + 1 > limit || tags[point + 1] != IPGUI_POINT_TAG_CUBIC)
                    return IPGUI_ERR_PARAM;

                c1 = pts[point];
                c2 = pts[point + 1];
                point += 2;

                if (point <= limit) {
                    if (tags[point] != IPGUI_POINT_TAG_ON)
                        return IPGUI_ERR_PARAM;
                    vector_cubic_to(ras, &c1, &c2, &pts[point]);
                    if (ras->overflow) return IPGUI_ERR_OVERFLOW;
                } else {
                    vector_cubic_to(ras, &c1, &c2, &v_start);
                    if (ras->overflow) return IPGUI_ERR_OVERFLOW;
                    implicit_close = 1;
                    point = limit;
                }
                break;
            }

            default:
                return IPGUI_ERR_PARAM;
            }
        }

        if (!implicit_close) {
            vector_line_to(ras, &v_start);
            if (ras->overflow) return IPGUI_ERR_OVERFLOW;
        }
    }

    return IPGUI_ERR_OK;
}

/* 扫描线面积 -> 8bit 覆盖率；规则与 ftgrays FT_FILL_RULE 一致 */
__IPGUI_STATIC__ __IPGUI_INLINE__ u8_t vector_area_to_coverage(
    s32_t             area,
    ipgui_fill_rule_t fill_rule)
{
    area >>= IPGUI_PIXEL_BITS * 2 + 1 - 8;

    if (area < 0)
        area = ~area;

    if (fill_rule == IPGUI_FILL_RULE_EVENODD) {
        area &= 511;
        if (area >= 256)
            area = 511 - area;
    } else {
        if (area > 255)
            area = 255;
    }

    return (u8_t)area;
}

__IPGUI_STATIC__ __IPGUI_INLINE__ void vector_span_set(
    u8_t         * dst,
    u8_t           coverage,
    ipgui_coord_t  len)
{
    if (len <= 0) return;

    if (len >= 16) {
        ipgui_memset(dst, coverage, (u32_t)len);
        return;
    }

    while (len -- > 0)
        *dst ++ = coverage;
}

/* 把当前 y 带内所有 cell 换算成覆盖率写入 mask */
__IPGUI_STATIC__ void vector_sweep(ipgui_vector_ras_t * ras)
{
    ipgui_coord_t y;

    for (y = ras->min_ey; y < ras->max_ey; y ++) {
        s32_t         idx  = ras->ycells[y - ras->min_ey];
        ipgui_coord_t x    = ras->min_ex;
        s32_t         cover = 0;
        u8_t        * line = ras->mask + (uintptr_t)(y - ras->y_origin) * ras->mask_stride;

        for (; idx != ras->cell_null; idx = g_vector_cell_pool[idx].next) {
            ipgui_vector_cell_t * cell = &g_vector_cell_pool[idx];
            s32_t area;

            if (cover != 0 && cell->x > x) {
                u8_t coverage = vector_area_to_coverage(cover, ras->fill_rule);
                vector_span_set(line + (x - ras->x_origin), coverage, cell->x - x);
            }

            cover = (s32_t)((u32_t)cover +
                    (u32_t)(cell->cover * (IPGUI_VECTOR_ONE_PIXEL * 2)));
            area  = (s32_t)((u32_t)cover - (u32_t)cell->area);

            if (area != 0 && cell->x >= ras->min_ex) {
                line[cell->x - ras->x_origin] =
                    vector_area_to_coverage(area, ras->fill_rule);
            }

            x = cell->x + 1;
        }

        if (cover != 0) {
            u8_t coverage = vector_area_to_coverage(cover, ras->fill_rule);
            vector_span_set(line + (x - ras->x_origin), coverage, ras->max_ex - x);
        }
    }
}

/* 对指定像素矩形（闭开区间）做一次完整光栅化，结果写入 mask */
__IPGUI_STATIC__ ipgui_err_t vector_rasterize(
    const ipgui_outline_t * outline,
    ipgui_fill_rule_t       fill_rule,
    ipgui_coord_t           x_min, ipgui_coord_t x_max,
    ipgui_coord_t           y_min, ipgui_coord_t y_max,
    u8_t                  * mask,
    ipgui_coord_t           mask_stride)
{
    ipgui_vector_ras_t ras;
    s32_t              ycells[IPGUI_VECTOR_YCEL_ROWS];
    ipgui_coord_t      bands[32];
    s32_t              band_idx;
    s32_t              height, band_rows;
    ipgui_coord_t      y;
    ipgui_err_t        err;

    if (x_min >= x_max || y_min >= y_max || !mask)
        return IPGUI_ERR_OK;

    ras.min_ex = 0; ras.max_ex = 0;
    ras.min_ey = 0; ras.max_ey = 0;
    ras.count_ey = 0;
    ras.ycells = ycells;
    ras.cell_free = 0;
    ras.cell_null = (s32_t)IPGUI_VECTOR_CELL_NUM - 1;
    ras.cell_ptr  = &g_vector_cell_pool[ras.cell_null];
    ras.x = 0; ras.y = 0;
    ras.mask = mask;
    ras.mask_stride = mask_stride;
    ras.x_origin = x_min;
    ras.y_origin = y_min;
    ras.fill_rule = fill_rule;
    ras.overflow = 0;

    height    = y_max - y_min;
    band_rows = (s32_t)IPGUI_VECTOR_CELL_NUM / 8;
    if (band_rows < 1) band_rows = 1;

    if (height > band_rows) {
        s32_t nbands = (height + band_rows - 1) / band_rows;
        band_rows = (height + nbands - 1) / nbands;
    }

    for (y = y_min; y < y_max; ) {
        ras.min_ey = y;
        y += band_rows;
        if (y > y_max) y = y_max;
        ras.max_ey = y;
        ras.count_ey = ras.max_ey - ras.min_ey;

        band_idx = 0;
        bands[1] = x_min;
        bands[0] = x_max;

        do {
            ras.min_ex = bands[band_idx + 1];
            ras.max_ex = bands[band_idx];

            /* 清空本 y 带的行链表，并初始化行链表哨兵 */
            for (s32_t i = 0; i < ras.count_ey; i ++)
                ycells[i] = ras.cell_null;

            g_vector_cell_pool[ras.cell_null].x     = IPGUI_COORD_MAX;
            g_vector_cell_pool[ras.cell_null].cover = 0;
            g_vector_cell_pool[ras.cell_null].area  = 0;
            g_vector_cell_pool[ras.cell_null].next  = ras.cell_null;

            ras.cell_free = 0;
            ras.cell_ptr  = &g_vector_cell_pool[ras.cell_null];
            ras.overflow  = 0;

            err = vector_decompose(&ras, outline);
            if (err == IPGUI_ERR_OK && ras.overflow)
                err = IPGUI_ERR_OVERFLOW;

            if (err == IPGUI_ERR_OK) {
                vector_sweep(&ras);
                band_idx --;
                continue;
            }

            if (err != IPGUI_ERR_OVERFLOW)
                return err;

            /* cell 池满：把当前 x 带对半切，先画左半再画右半 */
            {
                ipgui_coord_t mid = (bands[band_idx] - bands[band_idx + 1]) >> 1;

                if (mid == 0 ||
                    band_idx >= (s32_t)IPGUI_ARRAY_LEN(bands) - 2) {
                    return IPGUI_ERR_OVERFLOW;
                }

                band_idx ++;
                bands[band_idx + 1] = bands[band_idx];
                bands[band_idx]    += mid;
            }
        } while (band_idx >= 0);
    }

    return IPGUI_ERR_OK;
}

__IPGUI_API__ ipgui_err_t ipgui_draw_vector(
    ipgui_surf_t               * surf,
    ipgui_aabb_t               * clip,
    const ipgui_outline_t      * outline,
    const ipgui_vector_style_t * style)
{
    ipgui_aabb_t draw, self;
    ipgui_coord_t width, height;
    ipgui_coord_t res_h = 0;
    u8_t * mask;
    ipgui_coord_t y;
    ipgui_paint_t paint;

    if (!surf || !outline || !style)
        return IPGUI_ERR_PARAM;

    paint = style->paint;

    if (style->opacity < 3)
        return IPGUI_ERR_OK;

    if (outline->point_num == 0 || outline->contour_num == 0)
        return IPGUI_ERR_OK;

    if (!outline->points || !outline->contours || !outline->point_tags)
        return IPGUI_ERR_PARAM;

    /* 轮廓下标合法性与覆盖的像素包围盒 */
    {
        const ipgui_spoint_t * pts = outline->points;
        ipgui_scoord_t min_x = pts[0].x, max_x = pts[0].x;
        ipgui_scoord_t min_y = pts[0].y, max_y = pts[0].y;
        s32_t last_end = -1;

        for (u16_t i = 0; i < outline->contour_num; i ++) {
            s32_t end = (s32_t)outline->contours[i];
            if (end <= last_end || end >= (s32_t)outline->point_num)
                return IPGUI_ERR_PARAM;
            last_end = end;
        }
        if (outline->contours[outline->contour_num - 1] !=
            (u16_t)(outline->point_num - 1))
            return IPGUI_ERR_PARAM;

        for (u16_t i = 0; i < outline->point_num; i ++) {
            if (outline->point_tags[i] > IPGUI_POINT_TAG_CUBIC)
                return IPGUI_ERR_PARAM;
            if (pts[i].x < min_x) min_x = pts[i].x;
            if (pts[i].x > max_x) max_x = pts[i].x;
            if (pts[i].y < min_y) min_y = pts[i].y;
            if (pts[i].y > max_y) max_y = pts[i].y;
        }

        self.start.x = min_x >> IPGUI_PIXEL_BITS;
        self.end.x   = max_x >> IPGUI_PIXEL_BITS;
        self.start.y = min_y >> IPGUI_PIXEL_BITS;
        self.end.y   = max_y >> IPGUI_PIXEL_BITS;
    }

    if (clip) {
        if (0 != ipgui_aabb_overlap(&draw, clip, &surf->surf))
            return IPGUI_ERR_OK;
    } else {
        draw = surf->surf;
    }

    if (0 != ipgui_aabb_overlap(&draw, &draw, &self))
        return IPGUI_ERR_OK;

    width  = draw.end.x - draw.start.x + 1;
    height = draw.end.y - draw.start.y + 1;
    if (width <= 0 || height <= 0)
        return IPGUI_ERR_OK;

    mask = ipgui_mask_buf_acquire(width, height, &res_h);
    if (!mask || res_h <= 0) {
        ipgui_dbg_error("error: vector rasterization failed to acquire mask buffer\r\n");
        return IPGUI_ERR_NOMEM;
    }

    y = draw.start.y;
    while (y <= draw.end.y) {
        ipgui_coord_t slice_h = IPGUI_MIN(res_h, draw.end.y - y + 1);
        ipgui_aabb_t  mask_aabb;

        ipgui_memset(mask, 0, (u32_t)width * (u32_t)slice_h);

        {
            ipgui_err_t err = vector_rasterize(
                outline,
                style->fill_rule,
                draw.start.x, draw.end.x + 1,
                y, y + slice_h,
                mask, width);
            if (err != IPGUI_ERR_OK) {
                ipgui_mask_buf_free(mask);
                return err;
            }
        }

        mask_aabb.start.x = draw.start.x;
        mask_aabb.end.x   = draw.end.x;
        mask_aabb.start.y = y;
        mask_aabb.end.y   = y + slice_h - 1;

        ipgui_blend(surf, clip, &mask_aabb, &paint,
                    style->opacity, mask, &mask_aabb, style->blend_mode);

        y += slice_h;
    }

    ipgui_mask_buf_free(mask);
    return IPGUI_ERR_OK;
}
