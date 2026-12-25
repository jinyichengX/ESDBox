#ifndef IPGUI_DRAW_ELLIPSE_H
#define IPGUI_DRAW_ELLIPSE_H

#ifdef __cplusplus
extern "C" {
#endif

#include "ipgui_draw_vector.h"

typedef struct {
    ipgui_paint_t      paint;       /* 填充：纯色 / 渐变 / 图像 */
    u8_t               opacity;     /* 不透明度 0~255 */
    ipgui_blend_mode_t blend_mode;  /* 混合模式 */
} ipgui_ellipse_style_t;

/* 使用 ipgui_draw_vector 填充一个轴对齐椭圆。
 * cx/cy 为椭圆中心像素坐标，rx/ry 为水平/垂直半径（像素，整数）。
 */
extern __IPGUI_API__ ipgui_err_t ipgui_draw_ellipse(
    ipgui_surf_t            * surf,
    ipgui_aabb_t            * clip,
    ipgui_coord_t             cx,
    ipgui_coord_t             cy,
    ipgui_coord_t             rx,
    ipgui_coord_t             ry,
    const ipgui_ellipse_style_t * style);

#ifdef __cplusplus
}
#endif

#endif
