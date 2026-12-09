#include "ipgui_draw_line.h"
#include "ipgui_draw_arc.h"
#include "ipgui_edge_halfplane_mask.h"
#include "ipgui_edge_wdf_mask.h"
#include "ipgui_mask_buf.h"
#include "ipgui_debug.h"

/* draw a horizontal line */
__IPGUI_STATIC__ void ipgui_draw_hor_line(       
    ipgui_surf_t       * surf,
    ipgui_aabb_t       * clip,
    ipgui_line_t       * line,
    ipgui_line_style_t * style)
{
    ipgui_aabb_t self, draw;

    /* clip surf first */
    if (clip) {
        if (0 != ipgui_aabb_overlap(&draw, &surf->surf, clip))
            return;/* not intersect, then just return */
    } else {
        draw = surf->surf;
    }

    /* calc horizontal line region */
    self.start.x = IPGUI_MIN(line->start.x, line->end.x);
    self.end.x   = IPGUI_MAX(line->start.x, line->end.x);
    self.start.y = line->start.y - (style->width >> 1);
    self.end.y   = self.start.y  + style->width - 1;

    /* secondly, clip self */
    if (0 != ipgui_aabb_overlap(&draw, &self, &draw))
        return;/* not intersect, then just return */

    ipgui_blend(
        surf, 
        (ipgui_aabb_t *)0,
        &draw, 
        &style->paint, 
        style->opacity,
        (u8_t *)0,
        (ipgui_aabb_t *)0,
        style->blend_mode);

    if (style->cap == IPGUI_LINE_CAP_ROUND) {
        /* draw circle endpoints */
        ipgui_arc_t circle;
        circle.cx = line->start.x;
        circle.cy = line->start.y;
        circle.dir = IPGUI_ARC_DRAW_DIR_CCW;
        circle.er = style->width >> 1;
        circle.ir = 0;
        circle.start = 0;
        circle.angle = 360;

        ipgui_arc_style_t circle_style;
        circle_style.blend_mode = style->blend_mode;
        circle_style.sep_type = IPGUI_ARC_ENDPOINT_TYPE_BUTT;
        circle_style.eep_type = IPGUI_ARC_ENDPOINT_TYPE_BUTT;
        circle_style.opacity  = style->opacity;
        circle_style.paint    = style->paint;
        ipgui_draw_arc(surf, clip, &circle, &circle_style);

        circle.cx = line->end.x;
        circle.cy = line->end.y;
        ipgui_draw_arc(surf, clip, &circle, &circle_style);
    }
}

/* draw a vertical line */
__IPGUI_STATIC__ void ipgui_draw_ver_line(       
        ipgui_surf_t       * surf,
        ipgui_aabb_t       * clip,
        ipgui_line_t       * line,
        ipgui_line_style_t * style)
{
    ipgui_aabb_t self, draw;

    /* clip surf first */
    if (clip) {
        if (0 != ipgui_aabb_overlap(&draw, &surf->surf, clip))
            return;/* not intersect, then just return */
    } else {
        draw = surf->surf;
    }

    /* calc vertical line region */
    self.start.y = IPGUI_MIN(line->start.y, line->end.y);
    self.end.y   = IPGUI_MAX(line->start.y, line->end.y);
    self.start.x = line->start.x - (style->width >> 1);
    self.end.x   = self.start.x  + style->width - 1;

    /* secondly, clip self */
    if (0 != ipgui_aabb_overlap(&draw, &self, &draw))
        return;/* not intersect, then just return */

    ipgui_blend(
        surf, 
        (ipgui_aabb_t *)0,
        &draw, 
        &style->paint, 
        style->opacity,
        (u8_t *)0,
        (ipgui_aabb_t *)0,
        style->blend_mode);

    if (style->cap == IPGUI_LINE_CAP_ROUND) {
        /* draw circle endpoints */
        ipgui_arc_t circle;
        circle.cx = line->start.x;
        circle.cy = line->start.y;
        circle.dir = IPGUI_ARC_DRAW_DIR_CCW;
        circle.er = style->width >> 1;
        circle.ir = 0;
        circle.start = 0;
        circle.angle = 360;

        ipgui_arc_style_t circle_style;
        circle_style.blend_mode = style->blend_mode;
        circle_style.sep_type = IPGUI_ARC_ENDPOINT_TYPE_BUTT;
        circle_style.eep_type = IPGUI_ARC_ENDPOINT_TYPE_BUTT;
        circle_style.opacity  = style->opacity;
        circle_style.paint    = style->paint;
        ipgui_draw_arc(surf, clip, &circle, &circle_style);

        circle.cx = line->end.x;
        circle.cy = line->end.y;
        ipgui_draw_arc(surf, clip, &circle, &circle_style);
    }
}

extern void edge_clip_mask_with_aa(
    ipgui_edge_param_t   * edge,
    edge_halfplane_dir_t   edge_dir,
    u8_t                 * mask,
    ipgui_aabb_t         * mask_aabb,
    ipgui_coord_t          mask_stride);

__IPGUI_STATIC__ void init_cross_edge(
    ipgui_edge_wdf_param_t * param,
    u8_t                     se,/* 1 : edge start point, 0 : edge end point*/
    ipgui_edge_param_t     * res_param,
    edge_halfplane_dir_t   * res_dir)
{
    ipgui_coord_t deltax, deltay;
    ipgui_scoord_t cross_middle_x, cross_middle_y;

    /* y - y0 = (-dx/dy) * (x - x0) */ 
    deltax = 256; /* deltax = x - x0 */
    deltay = -param->dx * deltax / param->dy;
    if (deltay == 0) {
        if (param->dx > 0) deltay = -1;
        else deltay = 1;
    }

    if (se) {
        cross_middle_x = param->x1;
        cross_middle_y = param->y1;
    } else {
        cross_middle_x = param->x1 + param->dx;
        cross_middle_y = param->y1 + param->dy;
    }

    * res_param = ipgui_edge_param_init(
        (cross_middle_x + deltax) * 64,
        (cross_middle_y + deltay) * 64,
        (cross_middle_x - deltax) * 64,
        (cross_middle_y - deltay) * 64);

    if (param->dx > 0) { /* dx > 0 */
        if (se) * res_dir = EDGE_HALFPLANE_DIR_RIGHT;
        else * res_dir = EDGE_HALFPLANE_DIR_LEFT;
    } else { /* dx < 0 */
        if (se) * res_dir = EDGE_HALFPLANE_DIR_LEFT;
        else * res_dir = EDGE_HALFPLANE_DIR_RIGHT;
    }
}

__IPGUI_STATIC__ void ipgui_draw_skew_line(
    ipgui_surf_t       * surf,
    ipgui_aabb_t       * clip,
    ipgui_line_t       * line, 
    ipgui_line_style_t * style)/* style->cap must be IPGUI_LINE_CAP_BUTT */
{
    /* clip surf and get draw aabb */
    ipgui_aabb_t draw, self;
    if (clip) {
        if (0 != ipgui_aabb_overlap(&draw, &surf->surf, clip))
            return;/* not intersect, then just return */
    } else {
        draw = surf->surf;
    }

    /* calc line region and clip self with draw */
    ipgui_aabb_generate_with_points(&self, &line->start, 2);
    ipgui_aabb_expand(&self, (style->width >> 1) + (style->width & 1));

    if (0 != ipgui_aabb_overlap(&draw, &self, &draw))
        return;/* not intersect, then just return */

    /* allocate mask buffer first  */
    ipgui_coord_t draw_w, draw_h, res_h;

    draw_w = ipgui_aabb_width (&draw);
    draw_h = ipgui_aabb_height(&draw);

    /* 窄带填充 */
    u8_t * mask = ipgui_mask_buf_acquire(draw_w, 1, &res_h);
    if ((!res_h) || (!mask)) {
        ipgui_dbg_error("error: line rasterization failed to acquire mask buffer\r\n");
        return;
    }

    ipgui_edge_wdf_param_t param;
    param = ipgui_edge_wdf_param_init(
        line->start.x,
        line->start.y,
        line->end.x,
        line->end.y);

    ipgui_edge_wdf_mask_dsc_t mask_dsc;
    ipgui_gen_edge_wdf_mask_dsc(
        &mask_dsc,
        &param,
        draw.start.y,
        style->width);

    ipgui_edge_param_t   cross_start;
    edge_halfplane_dir_t cross_start_dir;
    ipgui_edge_param_t   cross_end;
    edge_halfplane_dir_t cross_end_dir;
    init_cross_edge(&param, 1, &cross_start, &cross_start_dir);
    init_cross_edge(&param, 0, &cross_end,   &cross_end_dir);

    ipgui_coord_t y;
    for (y = draw.start.y; y <= draw.end.y; y ++) {
        ipgui_coord_t x_left, x_right;
        ipgui_coord_t gx0, gx1, len;

        /* 与 ipgui_edge_wdf_mask 内部相同的跨度计算 */
        if (mask_dsc.x_idx.frac) {
            x_left  = mask_dsc.x_idx.inte - mask_dsc.x_half_span;
            x_right = mask_dsc.x_idx.inte + 1 + mask_dsc.x_half_span;
        } else {
            x_left  = mask_dsc.x_idx.inte - mask_dsc.x_half_span;
            x_right = mask_dsc.x_idx.inte + mask_dsc.x_half_span;
        }

        gx0 = IPGUI_MAX(x_left,  draw.start.x);
        gx1 = IPGUI_MIN(x_right, draw.end.x);

        if (gx0 <= gx1) {
            ipgui_aabb_t row;
            len = gx1 - gx0 + 1;

            ipgui_edge_wdf_mask(&mask_dsc, gx0, mask, len);

            row.start.x = gx0;
            row.end.x   = gx1;
            row.start.y = y;
            row.end.y   = y;

            edge_clip_mask_with_aa(
                &cross_start,
                cross_start_dir,
                mask,
                &row,
                len);
            edge_clip_mask_with_aa(
                &cross_end,
                cross_end_dir,
                mask,
                &row,
                len);

            ipgui_blend(
                surf,
                clip,
                &row,
                &style->paint,
                style->opacity,
                mask,
                &row,
                style->blend_mode);
        }

        ipgui_edge_wdf_mask_dsc_next_y(&mask_dsc);
    }

    if (style->cap == IPGUI_LINE_CAP_ROUND) {
        /* draw circle endpoints */
        ipgui_arc_t circle;
        circle.cx = line->start.x;
        circle.cy = line->start.y;
        circle.dir = IPGUI_ARC_DRAW_DIR_CCW;
        circle.er = style->width >> 1;
        circle.ir = 0;
        circle.start = 0;
        circle.angle = 360;

        ipgui_arc_style_t circle_style;
        circle_style.blend_mode = style->blend_mode;
        circle_style.sep_type = IPGUI_ARC_ENDPOINT_TYPE_BUTT;
        circle_style.eep_type = IPGUI_ARC_ENDPOINT_TYPE_BUTT;
        circle_style.opacity  = style->opacity;
        circle_style.paint    = style->paint;
        ipgui_draw_arc(surf, clip, &circle, &circle_style);

        circle.cx = line->end.x;
        circle.cy = line->end.y;
        ipgui_draw_arc(surf, clip, &circle, &circle_style);
    }

    ipgui_mask_buf_free(mask);
}

__IPGUI_API__ void ipgui_draw_line(       
    ipgui_surf_t       * surf,
    ipgui_aabb_t       * clip,
    ipgui_line_t       * line, 
    ipgui_line_style_t * style)
{
    if ((!surf) || (!line) || (!style))
        return;

    if ((style->opacity < 3) || (style->width < 1))
        return;

    if (line->start.x == line->end.x) 
        ipgui_draw_ver_line(surf, clip, line, style); 
    else if (line->start.y == line->end.y)
        ipgui_draw_hor_line(surf, clip, line, style);
    else
        ipgui_draw_skew_line(surf, clip, line, style);
}