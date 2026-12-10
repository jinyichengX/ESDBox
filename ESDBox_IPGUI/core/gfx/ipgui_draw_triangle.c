#include "ipgui_draw_triangle.h"
#include "ipgui_edge_halfplane_mask.h"
#include "ipgui_mask_buf.h"
#include "ipgui_memory.h"
#include "ipgui_debug.h"

/* 根据y值从小到大对三点进行排序 */
__IPGUI_STATIC__ void ipgui_sort3p_by_y(
    ipgui_point_t  * p1,
    ipgui_point_t  * p2,
    ipgui_point_t  * p3,
    ipgui_point_t ** sort_arr)
{
    if (p1->y <= p2->y && p1->y <= p3->y) {
        sort_arr[0] = p1;
        if (p2->y <= p3->y) {
            sort_arr[1] = p2;
            sort_arr[2] = p3;
        } else {
            sort_arr[1] = p3;
            sort_arr[2] = p2;
        }
    } else if (p2->y <= p1->y && p2->y <= p3->y) {
        sort_arr[0] = p2;
        if (p1->y <= p3->y) {
            sort_arr[1] = p1;
            sort_arr[2] = p3;
        } else {
            sort_arr[1] = p3;
            sort_arr[2] = p1;
        }
    } else {
        sort_arr[0] = p3;
        if (p1->y <= p2->y) {
            sort_arr[1] = p1;
            sort_arr[2] = p2;
        } else {
            sort_arr[1] = p2;
            sort_arr[2] = p1;
        }
    }
}

__IPGUI_STATIC__ void fill_mask_two_edges_line(
    u8_t                  * mask, 
    ipgui_coord_t           sx, 
    ipgui_coord_t           len,
    ipgui_edge_halfplane_mask_dsc_t * right, /* right's halfspan must be right */
    ipgui_edge_halfplane_mask_dsc_t * left)  /* left's  halfspan must be left   */
{
    ipgui_coord_t lx, rx;
    lx = right->x_start + 1; /* the first point which mask is 255 */
    rx = left->x_start  - 1; /* the first point which mask is 255 */

    /* 左侧抗锯齿区：范围 [sx, right->x_start]，全部由 right 边决定 */
    if (sx < lx) {
        ipgui_coord_t left_mask_len = lx - sx;
        left_mask_len = IPGUI_MIN(left_mask_len, len);
        ipgui_edge_halfplane_mask_line(right, sx, left_mask_len, mask);

        len  -= left_mask_len;
        if (!len) return;
        mask += left_mask_len;
        sx   += left_mask_len;
    }

    /* 中间 255 区 */
    if (rx >= lx) {
        if (sx <= rx) {
            ipgui_coord_t mid_mask_len = rx - sx + 1;
            mid_mask_len = IPGUI_MIN(mid_mask_len, len);
            ipgui_memset(mask, 255, mid_mask_len);

            len  -= mid_mask_len;
            if (!len) return;
            mask += mid_mask_len;
            sx   += mid_mask_len;
        }
    }

    /* 右侧抗锯齿区：由 left 边生成剩余部分 */
    ipgui_edge_halfplane_mask_line(left, sx, len, mask);
}

/* 估算一条边在水平方向上 mask>0(抗锯齿)的最大像素宽度, 用于窄带左右外扩 */
__IPGUI_STATIC__ ipgui_coord_t ipgui_tri_aa_margin(ipgui_edge_param_t * p)
{
    if (p->flatten) {
        if (p->delta_y <= 0) return 0x7FFF;   /* 近水平边退化: 保守取整行 */
        return (ipgui_coord_t)((65536 + p->delta_y - 1) / p->delta_y) + 2;
    }
    return 2;
}

__IPGUI_API__ void ipgui_draw_triangle(
    ipgui_surf_t           * surf, 
    ipgui_aabb_t           * clip,
    ipgui_point_t          * p1, 
    ipgui_point_t          * p2, 
    ipgui_point_t          * p3,
    ipgui_triangle_style_t * style)
{
    if (!surf || !style || style->opacity < 3)
        return;

    if ((!p1) || (!p2) || (!p3)) return;

    /* 规避共点退化: 任意两点重合 => 零长度边 => 边缘参数初始化会除零 */
    if ((p1->x == p2->x && p1->y == p2->y) ||
        (p2->x == p3->x && p2->y == p3->y) ||
        (p1->x == p3->x && p1->y == p3->y))
        return;

    ipgui_aabb_t draw;
    if (clip) {
        if (0 != ipgui_aabb_overlap(&draw, clip, &surf->surf))
            return;
    } else draw = surf->surf;

    ipgui_aabb_t self;
    self.start.x = IPGUI_MIN3(p1->x, p2->x, p3->x);
    self.end.x   = IPGUI_MAX3(p1->x, p2->x, p3->x);
    self.start.y = IPGUI_MIN3(p1->y, p2->y, p3->y);
    self.end.y   = IPGUI_MAX3(p1->y, p2->y, p3->y);
    if (0 != ipgui_aabb_overlap(&draw, &self, &draw))
        return;

    /* alloc mask buffer */
    ipgui_coord_t w;
    ipgui_coord_t res_h;
    w = ipgui_aabb_width (&draw);
    u8_t * mask = ipgui_mask_buf_acquire(w, 1, &res_h); 
    if ((!res_h) || (!mask)) {
        ipgui_dbg_error("error: triangle rasterization failed to acquire mask buffer\r\n");
        return;
    }

    ipgui_point_t * pa[3];
    ipgui_sort3p_by_y(p1, p2, p3, pa); 

    /* 初始化长边 (长边是y跨度最大的边pa[0]->pa[2]，而不是视觉上最长的边) */
    ipgui_edge_param_t e_long;
    e_long = ipgui_edge_param_init(pa[0]->x * 64, pa[0]->y * 64, pa[2]->x * 64, pa[2]->y * 64);

    /* 投影点判定法确定左右关系 */
    ipgui_edge_coord_t x_at_m = edge_x_at_y(&e_long, pa[1]->y);
    edge_halfplane_dir_t e_long_dir;  
    edge_halfplane_dir_t e_short_dir; 

    if ((pa[1]->x * 64) < x_at_m) {
        e_long_dir  = EDGE_HALFPLANE_DIR_LEFT;
        e_short_dir = EDGE_HALFPLANE_DIR_RIGHT;
    } else {
        e_long_dir  = EDGE_HALFPLANE_DIR_RIGHT;
        e_short_dir = EDGE_HALFPLANE_DIR_LEFT;
    }

    /* 光栅化下三角形 (pa[0] -> pa[1]) */
    if (pa[1]->y > pa[0]->y) {
        ipgui_aabb_t bottom_tri = draw;
        ipgui_coord_t end_y = pa[1]->y - 1;
        if (end_y < bottom_tri.start.y)
            goto _ras_top_tri;
        if (end_y< bottom_tri.end.y)
            bottom_tri.end.y = end_y;

        ipgui_edge_param_t e1 = ipgui_edge_param_init(pa[0]->x * 64, pa[0]->y * 64, pa[1]->x * 64, pa[1]->y * 64);

        ipgui_edge_halfplane_mask_dsc_t em1, em2;
        ipgui_coord_t y;
        ipgui_edge_halfplane_mask_dsc_t * e_left, * e_right;
        if (e_long_dir == EDGE_HALFPLANE_DIR_LEFT) {
            e_left  = &em2;
            e_right = &em1;
        } else if (e_long_dir == EDGE_HALFPLANE_DIR_RIGHT) {
            e_left  = &em1; 
            e_right = &em2;
        }
        /* 抗锯齿外扩量只与边参数(flatten/delta_y)有关, 与行无关, 循环外算一次 */
        ipgui_coord_t rmargin = ipgui_tri_aa_margin((e_long_dir == EDGE_HALFPLANE_DIR_LEFT) ? &e1 : &e_long);
        ipgui_coord_t lmargin = ipgui_tri_aa_margin((e_long_dir == EDGE_HALFPLANE_DIR_LEFT) ? &e_long : &e1);
        for (y = bottom_tri.start.y; y <= bottom_tri.end.y; y ++) {
            ipgui_gen_edge_halfplane_mask_dsc(&em1, e_short_dir, &e1,     y);
            ipgui_gen_edge_halfplane_mask_dsc(&em2, e_long_dir,  &e_long, y);

            /* 窄带: 两条边 dsc 的 x_start 定span, 两端各按对应边的抗锯齿宽度外扩 */
            ipgui_coord_t lox = e_right->x_start - rmargin;
            ipgui_coord_t hix = e_left->x_start  + lmargin;
            if (lox < bottom_tri.start.x) lox = bottom_tri.start.x;
            if (hix > bottom_tri.end.x)   hix = bottom_tri.end.x;
            if (lox > hix) continue;

            ipgui_coord_t len = hix - lox + 1;
            fill_mask_two_edges_line(mask, lox, len, e_right, e_left);

            ipgui_aabb_t row_aabb;
            row_aabb.start.x = lox; row_aabb.end.x = hix;
            row_aabb.start.y = y;   row_aabb.end.y = y;
            ipgui_blend(surf, (ipgui_aabb_t *)0, &row_aabb, &style->paint, style->opacity, mask, &row_aabb, style->blend_mode);
        }
    }

_ras_top_tri:
    /* 光栅化上三角形 (pa[1] -> pa[2]) */
    if (pa[2]->y > pa[1]->y) {
        ipgui_aabb_t top_tri = draw;
        ipgui_coord_t start_y = pa[1]->y + 1;
        if (start_y > top_tri.end.y) goto _ras_mid_line;
        if (start_y > top_tri.start.y) top_tri.start.y = start_y;

        ipgui_edge_param_t e1 = ipgui_edge_param_init(pa[1]->x * 64, pa[1]->y * 64, pa[2]->x * 64, pa[2]->y * 64);

        ipgui_edge_halfplane_mask_dsc_t em1, em2;
        ipgui_coord_t y;
        ipgui_edge_halfplane_mask_dsc_t * e_left, * e_right;
        if (e_long_dir == EDGE_HALFPLANE_DIR_LEFT) {
            e_left  = &em2;
            e_right = &em1;
        } else if (e_long_dir == EDGE_HALFPLANE_DIR_RIGHT) {
            e_left  = &em1;
            e_right = &em2;
        }
        /* 抗锯齿外扩量只与边参数(flatten/delta_y)有关, 与行无关, 循环外算一次 */
        ipgui_coord_t rmargin = ipgui_tri_aa_margin((e_long_dir == EDGE_HALFPLANE_DIR_LEFT) ? &e1 : &e_long);
        ipgui_coord_t lmargin = ipgui_tri_aa_margin((e_long_dir == EDGE_HALFPLANE_DIR_LEFT) ? &e_long : &e1);
        for (y = top_tri.start.y; y <= top_tri.end.y; y ++) {
            ipgui_gen_edge_halfplane_mask_dsc(&em1, e_short_dir, &e1,     y);
            ipgui_gen_edge_halfplane_mask_dsc(&em2, e_long_dir,  &e_long, y);

            /* 窄带: 两条边 dsc 的 x_start 定span, 两端各按对应边的抗锯齿宽度外扩 */
            ipgui_coord_t lox = e_right->x_start - rmargin;
            ipgui_coord_t hix = e_left->x_start  + lmargin;
            if (lox < top_tri.start.x) lox = top_tri.start.x;
            if (hix > top_tri.end.x)   hix = top_tri.end.x;
            if (lox > hix) continue;

            ipgui_coord_t len = hix - lox + 1;
            fill_mask_two_edges_line(mask, lox, len, e_right, e_left);

            ipgui_aabb_t row_aabb;
            row_aabb.start.x = lox; row_aabb.end.x = hix;
            row_aabb.start.y = y;   row_aabb.end.y = y;
            ipgui_blend(surf, (ipgui_aabb_t *)0, &row_aabb, &style->paint, style->opacity, mask, &row_aabb, style->blend_mode);
        }
    }

_ras_mid_line:
    /* 这里单独渲染pa[1].y所在的行 */
    if (pa[1]->y >= draw.start.y && pa[1]->y <= draw.end.y) {
        ipgui_aabb_t mask_aabb;
        mask_aabb.start.x = draw.start.x;
        mask_aabb.end.x   = draw.end.x;
        mask_aabb.start.y = pa[1]->y;
        mask_aabb.end.y   = pa[1]->y;
        
        ipgui_edge_param_t e_short1 = ipgui_edge_param_init(pa[0]->x * 64, pa[0]->y * 64, pa[1]->x * 64, pa[1]->y * 64);
        ipgui_edge_param_t e_short2 = ipgui_edge_param_init(pa[1]->x * 64, pa[1]->y * 64, pa[2]->x * 64, pa[2]->y * 64);

        ipgui_edge_halfplane_mask_dsc_t em1, em2, em3;
        ipgui_gen_edge_halfplane_mask_dsc(&em1, e_short_dir, &e_short1, mask_aabb.start.y);
        ipgui_gen_edge_halfplane_mask_dsc(&em3, e_short_dir, &e_short2, mask_aabb.start.y);
        ipgui_gen_edge_halfplane_mask_dsc(&em2, e_long_dir,  &e_long,   mask_aabb.start.y);

        u8_t * mask_buf = mask; 
        u8_t m1, m2, m3;
        
        for (s32_t j = 0; j < w; j ++) {
            m1 = ipgui_edge_halfplane_mask(&em1, mask_aabb.start.x + j);
            m2 = ipgui_edge_halfplane_mask(&em2, mask_aabb.start.x + j);
            m3 = ipgui_edge_halfplane_mask(&em3, mask_aabb.start.x + j);
            mask_buf[j] = ((u32_t)m1 * m2 * m3 + 65535) >> 16;
        }
        ipgui_blend(surf, (ipgui_aabb_t *)0, &mask_aabb, &style->paint, style->opacity, mask, &mask_aabb, style->blend_mode);
    }
}
