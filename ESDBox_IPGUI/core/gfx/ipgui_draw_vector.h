#ifndef IPGUI_DRAW_VECTOR_H
#define IPGUI_DRAW_VECTOR_H

#ifdef __cplusplus
extern "C" {
#endif

#include "ipgui_core.h"
#include "ipgui_prim.h"
#include "ipgui_blend.h"

typedef enum {
    IPGUI_POINT_TAG_ON = 0,     /* 轮廓上的锚点 */
    IPGUI_POINT_TAG_CONIC = 1,  /* 二次贝塞尔控制点，可连续出现，隐式锚点取相邻控制点中点 */
    IPGUI_POINT_TAG_CUBIC = 2,  /* 三次贝塞尔控制点，必须成对出现；若后面还有轮廓点则后跟 ON 点 */
    IPGUI_POINT_TAG_OFF = 3     /* 保留，当前光栅化器不支持 */
} ipgui_point_tag_t;

typedef enum {
    IPGUI_FILL_RULE_NONZERO = 0,    /* 非零环绕 */
    IPGUI_FILL_RULE_EVENODD         /* 奇偶 */
} ipgui_fill_rule_t;

typedef struct {
    ipgui_spoint_t * points;      /* 26.6 屏幕坐标（y 向下），所有轮廓共用 */
    u16_t            point_num;   /* points / point_tags 的元素数 */
    u16_t            contour_num; /* 轮廓数量 */
    u16_t          * contours;    /* 每条轮廓最后一点在 points 中的下标（闭区间） */
    u8_t           * point_tags;  /* ipgui_point_tag_t 类型的值 */
} ipgui_outline_t;

typedef struct {
    ipgui_paint_t      paint;      
    u8_t               opacity;   
    ipgui_blend_mode_t blend_mode;
    ipgui_fill_rule_t  fill_rule;  /* 填充规则：非零环绕 / 奇偶 */
} ipgui_vector_style_t;

extern __IPGUI_API__ ipgui_err_t ipgui_draw_vector(
    ipgui_surf_t               * surf,
    ipgui_aabb_t               * clip,
    const ipgui_outline_t      * outline,
    const ipgui_vector_style_t * style);

#ifdef __cplusplus
}
#endif

#endif
