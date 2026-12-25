#include "ipgui_draw_ellipse.h"

/* 三次贝塞尔近似椭圆的控制点系数：
 * k = 0.5522847498307936，使用 Q12 定点数，误差约 7e-5。
 */
#define IPGUI_ELLIPSE_KAPPA_Q12 2262

static ipgui_scoord_t ellipse_ctrl_offset(ipgui_scoord_t r_units)
{
    /* r_units * k，四舍五入 */
    return (ipgui_scoord_t)(((u32_t)r_units * IPGUI_ELLIPSE_KAPPA_Q12 + 2048U) >> 12);
}

__IPGUI_API__ ipgui_err_t ipgui_draw_ellipse(
    ipgui_surf_t            * surf,
    ipgui_aabb_t            * clip,
    ipgui_coord_t             cx,
    ipgui_coord_t             cy,
    ipgui_coord_t             rx,
    ipgui_coord_t             ry,
    const ipgui_ellipse_style_t * style)
{
    ipgui_vector_style_t vector_style;
    ipgui_spoint_t pts[13];
    u8_t           tags[13] = {
        IPGUI_POINT_TAG_ON,
        IPGUI_POINT_TAG_CUBIC, IPGUI_POINT_TAG_CUBIC, IPGUI_POINT_TAG_ON,
        IPGUI_POINT_TAG_CUBIC, IPGUI_POINT_TAG_CUBIC, IPGUI_POINT_TAG_ON,
        IPGUI_POINT_TAG_CUBIC, IPGUI_POINT_TAG_CUBIC, IPGUI_POINT_TAG_ON,
        IPGUI_POINT_TAG_CUBIC, IPGUI_POINT_TAG_CUBIC, IPGUI_POINT_TAG_ON
    };
    u16_t contour_end = 12;
    ipgui_outline_t outline;
    ipgui_scoord_t cx_u, cy_u, rx_u, ry_u, dx_u, dy_u;

    if ((!surf) || (!style))
        return IPGUI_ERR_PARAM;
    if ((rx <= 0) || (ry <= 0))
        return IPGUI_ERR_OK;

    cx_u = (ipgui_scoord_t)cx * 64; /* 26.6 定点：1 像素 = 64 */
    cy_u = (ipgui_scoord_t)cy * 64;
    rx_u = (ipgui_scoord_t)rx * 64;
    ry_u = (ipgui_scoord_t)ry * 64;

    dx_u = ellipse_ctrl_offset(rx_u);
    dy_u = ellipse_ctrl_offset(ry_u);

    /* 从顶部开始，顺时针用 4 段三次贝塞尔闭合 */
    pts[0].x  = cx_u;
    pts[0].y  = cy_u - ry_u;

    pts[1].x  = cx_u + dx_u;
    pts[1].y  = cy_u - ry_u;
    pts[2].x  = cx_u + rx_u;
    pts[2].y  = cy_u - dy_u;
    pts[3].x  = cx_u + rx_u;
    pts[3].y  = cy_u;

    pts[4].x  = cx_u + rx_u;
    pts[4].y  = cy_u + dy_u;
    pts[5].x  = cx_u + dx_u;
    pts[5].y  = cy_u + ry_u;
    pts[6].x  = cx_u;
    pts[6].y  = cy_u + ry_u;

    pts[7].x  = cx_u - dx_u;
    pts[7].y  = cy_u + ry_u;
    pts[8].x  = cx_u - rx_u;
    pts[8].y  = cy_u + dy_u;
    pts[9].x  = cx_u - rx_u;
    pts[9].y  = cy_u;

    pts[10].x = cx_u - rx_u;
    pts[10].y = cy_u - dy_u;
    pts[11].x = cx_u - dx_u;
    pts[11].y = cy_u - ry_u;
    pts[12].x = cx_u;
    pts[12].y = cy_u - ry_u;

    outline.points     = pts;
    outline.point_num  = 13;
    outline.contour_num = 1;
    outline.contours   = &contour_end;
    outline.point_tags = tags;

    vector_style.paint      = style->paint;
    vector_style.opacity    = style->opacity;
    vector_style.blend_mode = style->blend_mode;
    vector_style.fill_rule  = IPGUI_FILL_RULE_NONZERO;

    return ipgui_draw_vector(surf, clip, &outline, &vector_style);
}
