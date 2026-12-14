#ifndef IPGUI_STYLE_H
#define IPGUI_STYLE_H

#ifdef __cplusplus
extern "C" {
#endif

#include "ipgui_types.h"
#include "ipgui_blend.h"
#include "ipgui_box_style.h"
#include "ipgui_draw_box_background.h"
#include "ipgui_draw_box_border.h"
#include "ipgui_draw_box_shadow.h"
#include "ipgui_draw_arc.h"
#include "ipgui_draw_line.h"
#include "ipgui_draw_triangle.h"
#include "ipgui_draw_image.h"
#include "ipgui_draw_icon.h"
#include "ipgui_draw_filled_circle.h"
#include "ipgui_draw_builtin_font.h"

typedef enum {
    /* box shape */
    IPGUI_BOX_LEFT_PADDING = 0,
    IPGUI_BOX_RIGHT_PADDING,
    IPGUI_BOX_TOP_PADDING,
    IPGUI_BOX_BOTTOM_PADDING,
    IPGUI_BOX_LEFT_TOP_RADIUS,
    IPGUI_BOX_LEFT_BOTTOM_RADIUS,
    IPGUI_BOX_RIGHT_TOP_RADIUS,
    IPGUI_BOX_RIGHT_BOTTOM_RADIUS,

    /* box background */
    IPGUI_BOX_BG_PAINT_TYPE,
    IPGUI_BOX_BG_OPACITY,
    IPGUI_BOX_BG_BLEND_MODE,
    IPGUI_BOX_BG_COLOR,
    IPGUI_BOX_BG_GRAD_COLOR,
    IPGUI_BOX_BG_IMAGE,

    /* box border */
    IPGUI_BOX_BORDER_PAINT_TYPE,
    IPGUI_BOX_BORDER_OPACITY,
    IPGUI_BOX_BORDER_BLEND_MODE,
    IPGUI_BOX_BORDER_COLOR,
    IPGUI_BOX_BORDER_GRAD_COLOR,
    IPGUI_BOX_BORDER_IMAGE,
    IPGUI_BOX_BORDER_WIDTH,

    /* box outer shadow */
    IPGUI_BOX_SHADOW_PAINT_TYPE,
    IPGUI_BOX_SHADOW_OPACITY,
    IPGUI_BOX_SHADOW_BLEND_MODE,
    IPGUI_BOX_SHADOW_BLUR,
    IPGUI_BOX_SHADOW_SPREAD,
    IPGUI_BOX_SHADOW_OFFSET_X,
    IPGUI_BOX_SHADOW_OFFSET_Y,
    IPGUI_BOX_SHADOW_COLOR,
    IPGUI_BOX_SHADOW_GRAD_COLOR,
    IPGUI_BOX_SHADOW_IMAGE,

    /* arc */
    IPGUI_ARC_PAINT_TYPE,
    IPGUI_ARC_OPACITY,
    IPGUI_ARC_BLEND_MODE,
    IPGUI_ARC_COLOR,
    IPGUI_ARC_GRAD_COLOR,
    IPGUI_ARC_IMAGE,
    IPGUI_ARC_SEP_TYPE,
    IPGUI_ARC_EEP_STYLE,

    /* line */
    IPGUI_LINE_PAINT_TYPE,
    IPGUI_LINE_OPACITY,
    IPGUI_LINE_BLEND_MODE,
    IPGUI_LINE_COLOR,
    IPGUI_LINE_GRAD_COLOR,
    IPGUI_LINE_IMAGE,
    IPGUI_LINE_CAP,
    IPGUI_LINE_WIDTH,

    /* triangle */
    IPGUI_TRIANGLE_PAINT_TYPE,
    IPGUI_TRIANGLE_OPACITY,
    IPGUI_TRIANGLE_BLEND_MODE,
    IPGUI_TRIANGLE_COLOR,
    IPGUI_TRIANGLE_GRAD_COLOR,
    IPGUI_TRIANGLE_IMAGE,

    /* image */
    IPGUI_IMAGE_OPACITY,
    IPGUI_IMAGE_BLEND_MODE,

    /* icon */
    IPGUI_ICON_PAINT_TYPE,
    IPGUI_ICON_OPACITY,
    IPGUI_ICON_BLEND_MODE,
    IPGUI_ICON_COLOR,
    IPGUI_ICON_GRAD_COLOR,
    IPGUI_ICON_IMAGE,

    /* filled circle */
    IPGUI_FILLED_CIRCLE_PAINT_TYPE,
    IPGUI_FILLED_CIRCLE_OPACITY,
    IPGUI_FILLED_CIRCLE_BLEND_MODE,
    IPGUI_FILLED_CIRCLE_COLOR,
    IPGUI_FILLED_CIRCLE_GRAD_COLOR,
    IPGUI_FILLED_CIRCLE_IMAGE,

    /* text */
    IPGUI_TEXT_FONT,
    IPGUI_TEXT_PAINT_TYPE,
    IPGUI_TEXT_OPACITY,
    IPGUI_TEXT_LINE_SPACING,
    IPGUI_TEXT_BLEND_MODE,
    IPGUI_TEXT_COLOR,
    IPGUI_TEXT_GRAD_COLOR,
    IPGUI_TEXT_IMAGE,

    /* text shadow */
    IPGUI_TEXT_SHADOW_COLOR,
    IPGUI_TEXT_SHADOW_OPACITY,
    IPGUI_TEXT_SHADOW_BLUR,
    IPGUI_TEXT_SHADOW_OFFSET_X,
    IPGUI_TEXT_SHADOW_OFFSET_Y,
    IPGUI_TEXT_SHADOW_QUALITY,
    IPGUI_TEXT_SHADOW_BLEND_MODE,

    IPGUI_STYLE_PROP_MAX
} ipgui_style_prop_t;

/*
 * 属性值：成员按“类型”划分，读写时成员必须与 gfx 中对应字段的类型一致。
 *
 *  - 颜色类属性          -> color
 *  - 混合模式            -> blend_mode
 *  - 画刷类型            -> paint_type
 *  - 渐变 / 图片         -> grad_src / image_src
 *  - 线帽                -> line_cap
 *  - 圆弧端点            -> arc_endpoint
 *  - 字体                -> font
 *  - 文字阴影质量        -> shadow_quality
 *  - ipgui_coord_t 属性  -> val1
 *  - u8_t 属性           -> val2
 *  - u16_t 属性          -> val3
 *  - u32_t 属性          -> val4
 *  - s8_t 属性           -> val5
 *  - s16_t 属性          -> val6
 *  - s32_t 属性          -> val7
 *
 * grad_src / image_src 只保存指针，指向的数据生命周期由调用者保证，
 * 必须覆盖到实际绘制完成。
 */
typedef union {
    ipgui_paint_type_t   paint_type;
    ipgui_blend_mode_t   blend_mode;
    ipgui_coord_t        val1;
    u8_t                 val2;
    u16_t                val3;
    u32_t                val4;
    s8_t                 val5;
    s16_t                val6;
    s32_t                val7;
    ipgui_line_cap_t     line_cap;
    ipgui_arc_endpoint_type_t arc_endpoint;
    ipgui_text_shadow_quality_t shadow_quality;
    ipgui_color_t        color;
    ipgui_grad_src_t   * grad_src;
    ipgui_image_src_t  * image_src;
    const ipgui_font_t * font;
}ipgui_style_val_t;

typedef struct {
    ipgui_style_prop_t   props;
    ipgui_style_val_t    vals;
}ipgui_style_item_t;

/* 样式items内存由调用者提供 */
typedef struct {
    ipgui_style_item_t * items;
    u32_t                count;      /* 已使用的属性数 */
    u32_t                capacity;   /* items能容纳的条目数 */
}ipgui_style_t;


__IPGUI_API__ void ipgui_style_init(ipgui_style_t * style,
                                    ipgui_style_item_t * items, u32_t capacity);

__IPGUI_API__ void ipgui_style_clear(ipgui_style_t * style);

__IPGUI_API__ ipgui_err_t ipgui_style_copy(ipgui_style_t * dst,
                                           const ipgui_style_t * src);

__IPGUI_API__ ipgui_err_t ipgui_style_merge(ipgui_style_t * dst,
                                            const ipgui_style_t * src);


__IPGUI_API__ s32_t ipgui_style_has(const ipgui_style_t * style,
                                    ipgui_style_prop_t prop);

__IPGUI_API__ s32_t ipgui_style_get(const ipgui_style_t * style,
                                    ipgui_style_prop_t prop,
                                    ipgui_style_val_t * out);

/* 属性未显式设置时的默认值；非法属性返回 0，out 可为 NULL */
__IPGUI_API__ s32_t ipgui_style_prop_default(ipgui_style_prop_t prop,
                                             ipgui_style_val_t * out);

__IPGUI_API__ ipgui_err_t ipgui_style_set(ipgui_style_t * style,
                                          ipgui_style_prop_t prop,
                                          ipgui_style_val_t vals);

/* box shape */
__IPGUI_API__ ipgui_err_t ipgui_style_set_box_left_padding(
    ipgui_style_t * style, ipgui_coord_t val);
__IPGUI_API__ ipgui_err_t ipgui_style_set_box_right_padding(
    ipgui_style_t * style, ipgui_coord_t val);
__IPGUI_API__ ipgui_err_t ipgui_style_set_box_top_padding(
    ipgui_style_t * style, ipgui_coord_t val);
__IPGUI_API__ ipgui_err_t ipgui_style_set_box_bottom_padding(
    ipgui_style_t * style, ipgui_coord_t val);
__IPGUI_API__ ipgui_err_t ipgui_style_set_box_left_top_radius(
    ipgui_style_t * style, ipgui_coord_t val);
__IPGUI_API__ ipgui_err_t ipgui_style_set_box_left_bottom_radius(
    ipgui_style_t * style, ipgui_coord_t val);
__IPGUI_API__ ipgui_err_t ipgui_style_set_box_right_top_radius(
    ipgui_style_t * style, ipgui_coord_t val);
__IPGUI_API__ ipgui_err_t ipgui_style_set_box_right_bottom_radius(
    ipgui_style_t * style, ipgui_coord_t val);

/* box background */
__IPGUI_API__ ipgui_err_t ipgui_style_set_box_bg_paint_type(
    ipgui_style_t * style, ipgui_paint_type_t val);
__IPGUI_API__ ipgui_err_t ipgui_style_set_box_bg_opacity(
    ipgui_style_t * style, u8_t val);
__IPGUI_API__ ipgui_err_t ipgui_style_set_box_bg_blend_mode(
    ipgui_style_t * style, ipgui_blend_mode_t val);
__IPGUI_API__ ipgui_err_t ipgui_style_set_box_bg_color(
    ipgui_style_t * style, ipgui_color_t val);
__IPGUI_API__ ipgui_err_t ipgui_style_set_box_bg_grad(
    ipgui_style_t * style, ipgui_grad_src_t * val);
__IPGUI_API__ ipgui_err_t ipgui_style_set_box_bg_image(
    ipgui_style_t * style, ipgui_image_src_t * val);

/* box border */
__IPGUI_API__ ipgui_err_t ipgui_style_set_box_border_paint_type(
    ipgui_style_t * style, ipgui_paint_type_t val);
__IPGUI_API__ ipgui_err_t ipgui_style_set_box_border_opacity(
    ipgui_style_t * style, u8_t val);
__IPGUI_API__ ipgui_err_t ipgui_style_set_box_border_blend_mode(
    ipgui_style_t * style, ipgui_blend_mode_t val);
__IPGUI_API__ ipgui_err_t ipgui_style_set_box_border_color(
    ipgui_style_t * style, ipgui_color_t val);
__IPGUI_API__ ipgui_err_t ipgui_style_set_box_border_grad(
    ipgui_style_t * style, ipgui_grad_src_t * val);
__IPGUI_API__ ipgui_err_t ipgui_style_set_box_border_image(
    ipgui_style_t * style, ipgui_image_src_t * val);
__IPGUI_API__ ipgui_err_t ipgui_style_set_box_border_width(
    ipgui_style_t * style, ipgui_coord_t val);

/* box outer shadow */
__IPGUI_API__ ipgui_err_t ipgui_style_set_box_shadow_paint_type(
    ipgui_style_t * style, ipgui_paint_type_t val);
__IPGUI_API__ ipgui_err_t ipgui_style_set_box_shadow_opacity(
    ipgui_style_t * style, u8_t val);
__IPGUI_API__ ipgui_err_t ipgui_style_set_box_shadow_blend_mode(
    ipgui_style_t * style, ipgui_blend_mode_t val);
__IPGUI_API__ ipgui_err_t ipgui_style_set_box_shadow_blur(
    ipgui_style_t * style, ipgui_coord_t val);
__IPGUI_API__ ipgui_err_t ipgui_style_set_box_shadow_spread(
    ipgui_style_t * style, ipgui_coord_t val);
__IPGUI_API__ ipgui_err_t ipgui_style_set_box_shadow_offset_x(
    ipgui_style_t * style, ipgui_coord_t val);
__IPGUI_API__ ipgui_err_t ipgui_style_set_box_shadow_offset_y(
    ipgui_style_t * style, ipgui_coord_t val);
__IPGUI_API__ ipgui_err_t ipgui_style_set_box_shadow_color(
    ipgui_style_t * style, ipgui_color_t val);
__IPGUI_API__ ipgui_err_t ipgui_style_set_box_shadow_grad(
    ipgui_style_t * style, ipgui_grad_src_t * val);
__IPGUI_API__ ipgui_err_t ipgui_style_set_box_shadow_image(
    ipgui_style_t * style, ipgui_image_src_t * val);

/* arc */
__IPGUI_API__ ipgui_err_t ipgui_style_set_arc_paint_type(
    ipgui_style_t * style, ipgui_paint_type_t val);
__IPGUI_API__ ipgui_err_t ipgui_style_set_arc_opacity(
    ipgui_style_t * style, u8_t val);
__IPGUI_API__ ipgui_err_t ipgui_style_set_arc_blend_mode(
    ipgui_style_t * style, ipgui_blend_mode_t val);
__IPGUI_API__ ipgui_err_t ipgui_style_set_arc_color(
    ipgui_style_t * style, ipgui_color_t val);
__IPGUI_API__ ipgui_err_t ipgui_style_set_arc_grad(
    ipgui_style_t * style, ipgui_grad_src_t * val);
__IPGUI_API__ ipgui_err_t ipgui_style_set_arc_image(
    ipgui_style_t * style, ipgui_image_src_t * val);
__IPGUI_API__ ipgui_err_t ipgui_style_set_arc_sep_type(
    ipgui_style_t * style, ipgui_arc_endpoint_type_t val);
__IPGUI_API__ ipgui_err_t ipgui_style_set_arc_eep_type(
    ipgui_style_t * style, ipgui_arc_endpoint_type_t val);

/* line */
__IPGUI_API__ ipgui_err_t ipgui_style_set_line_paint_type(
    ipgui_style_t * style, ipgui_paint_type_t val);
__IPGUI_API__ ipgui_err_t ipgui_style_set_line_opacity(
    ipgui_style_t * style, u8_t val);
__IPGUI_API__ ipgui_err_t ipgui_style_set_line_blend_mode(
    ipgui_style_t * style, ipgui_blend_mode_t val);
__IPGUI_API__ ipgui_err_t ipgui_style_set_line_color(
    ipgui_style_t * style, ipgui_color_t val);
__IPGUI_API__ ipgui_err_t ipgui_style_set_line_grad(
    ipgui_style_t * style, ipgui_grad_src_t * val);
__IPGUI_API__ ipgui_err_t ipgui_style_set_line_image(
    ipgui_style_t * style, ipgui_image_src_t * val);
__IPGUI_API__ ipgui_err_t ipgui_style_set_line_cap(
    ipgui_style_t * style, ipgui_line_cap_t val);
__IPGUI_API__ ipgui_err_t ipgui_style_set_line_width(
    ipgui_style_t * style, ipgui_coord_t val);

/* triangle */
__IPGUI_API__ ipgui_err_t ipgui_style_set_triangle_paint_type(
    ipgui_style_t * style, ipgui_paint_type_t val);
__IPGUI_API__ ipgui_err_t ipgui_style_set_triangle_opacity(
    ipgui_style_t * style, u8_t val);
__IPGUI_API__ ipgui_err_t ipgui_style_set_triangle_blend_mode(
    ipgui_style_t * style, ipgui_blend_mode_t val);
__IPGUI_API__ ipgui_err_t ipgui_style_set_triangle_color(
    ipgui_style_t * style, ipgui_color_t val);
__IPGUI_API__ ipgui_err_t ipgui_style_set_triangle_grad(
    ipgui_style_t * style, ipgui_grad_src_t * val);
__IPGUI_API__ ipgui_err_t ipgui_style_set_triangle_image(
    ipgui_style_t * style, ipgui_image_src_t * val);

/* image */
__IPGUI_API__ ipgui_err_t ipgui_style_set_image_opacity(
    ipgui_style_t * style, u8_t val);
__IPGUI_API__ ipgui_err_t ipgui_style_set_image_blend_mode(
    ipgui_style_t * style, ipgui_blend_mode_t val);

/* icon */
__IPGUI_API__ ipgui_err_t ipgui_style_set_icon_paint_type(
    ipgui_style_t * style, ipgui_paint_type_t val);
__IPGUI_API__ ipgui_err_t ipgui_style_set_icon_opacity(
    ipgui_style_t * style, u8_t val);
__IPGUI_API__ ipgui_err_t ipgui_style_set_icon_blend_mode(
    ipgui_style_t * style, ipgui_blend_mode_t val);
__IPGUI_API__ ipgui_err_t ipgui_style_set_icon_color(
    ipgui_style_t * style, ipgui_color_t val);
__IPGUI_API__ ipgui_err_t ipgui_style_set_icon_grad(
    ipgui_style_t * style, ipgui_grad_src_t * val);
__IPGUI_API__ ipgui_err_t ipgui_style_set_icon_image(
    ipgui_style_t * style, ipgui_image_src_t * val);

/* filled circle */
__IPGUI_API__ ipgui_err_t ipgui_style_set_filled_circle_paint_type(
    ipgui_style_t * style, ipgui_paint_type_t val);
__IPGUI_API__ ipgui_err_t ipgui_style_set_filled_circle_opacity(
    ipgui_style_t * style, u8_t val);
__IPGUI_API__ ipgui_err_t ipgui_style_set_filled_circle_blend_mode(
    ipgui_style_t * style, ipgui_blend_mode_t val);
__IPGUI_API__ ipgui_err_t ipgui_style_set_filled_circle_color(
    ipgui_style_t * style, ipgui_color_t val);
__IPGUI_API__ ipgui_err_t ipgui_style_set_filled_circle_grad(
    ipgui_style_t * style, ipgui_grad_src_t * val);
__IPGUI_API__ ipgui_err_t ipgui_style_set_filled_circle_image(
    ipgui_style_t * style, ipgui_image_src_t * val);

/* text */
__IPGUI_API__ ipgui_err_t ipgui_style_set_text_font(
    ipgui_style_t * style, const ipgui_font_t * val);
__IPGUI_API__ ipgui_err_t ipgui_style_set_text_paint_type(
    ipgui_style_t * style, ipgui_paint_type_t val);
__IPGUI_API__ ipgui_err_t ipgui_style_set_text_opacity(
    ipgui_style_t * style, u8_t val);
__IPGUI_API__ ipgui_err_t ipgui_style_set_text_line_spacing(
    ipgui_style_t * style, u16_t val);
__IPGUI_API__ ipgui_err_t ipgui_style_set_text_blend_mode(
    ipgui_style_t * style, ipgui_blend_mode_t val);
__IPGUI_API__ ipgui_err_t ipgui_style_set_text_color(
    ipgui_style_t * style, ipgui_color_t val);
__IPGUI_API__ ipgui_err_t ipgui_style_set_text_grad(
    ipgui_style_t * style, ipgui_grad_src_t * val);
__IPGUI_API__ ipgui_err_t ipgui_style_set_text_image(
    ipgui_style_t * style, ipgui_image_src_t * val);

/* text shadow */
__IPGUI_API__ ipgui_err_t ipgui_style_set_text_shadow_color(
    ipgui_style_t * style, ipgui_color_t val);
__IPGUI_API__ ipgui_err_t ipgui_style_set_text_shadow_opacity(
    ipgui_style_t * style, u8_t val);
__IPGUI_API__ ipgui_err_t ipgui_style_set_text_shadow_blur(
    ipgui_style_t * style, ipgui_coord_t val);
__IPGUI_API__ ipgui_err_t ipgui_style_set_text_shadow_offset_x(
    ipgui_style_t * style, ipgui_coord_t val);
__IPGUI_API__ ipgui_err_t ipgui_style_set_text_shadow_offset_y(
    ipgui_style_t * style, ipgui_coord_t val);
__IPGUI_API__ ipgui_err_t ipgui_style_set_text_shadow_quality(
    ipgui_style_t * style, ipgui_text_shadow_quality_t val);
__IPGUI_API__ ipgui_err_t ipgui_style_set_text_shadow_blend_mode(
    ipgui_style_t * style, ipgui_blend_mode_t val);

__IPGUI_API__ s32_t ipgui_style_remove(ipgui_style_t * style,
                                       ipgui_style_prop_t prop);

/* 应用到绘制参数 */
__IPGUI_API__ void ipgui_style_apply_box_shape(
    const ipgui_style_t * style, ipgui_box_style_t * out);

__IPGUI_API__ void ipgui_style_apply_box_bg(
    const ipgui_style_t * style, ipgui_box_bg_style_t * out);

__IPGUI_API__ void ipgui_style_apply_box_border(
    const ipgui_style_t * style, ipgui_box_border_style_t * out);

__IPGUI_API__ void ipgui_style_apply_box_shadow(
    const ipgui_style_t * style, ipgui_box_outer_shadow_style_t * out);

__IPGUI_API__ void ipgui_style_apply_arc(
    const ipgui_style_t * style, ipgui_arc_style_t * out);

__IPGUI_API__ void ipgui_style_apply_line(
    const ipgui_style_t * style, ipgui_line_style_t * out);

__IPGUI_API__ void ipgui_style_apply_triangle(
    const ipgui_style_t * style, ipgui_triangle_style_t * out);

__IPGUI_API__ void ipgui_style_apply_image(
    const ipgui_style_t * style, ipgui_image_draw_style_t * out);

__IPGUI_API__ void ipgui_style_apply_icon(
    const ipgui_style_t * style, ipgui_draw_icon_style_t * out);

__IPGUI_API__ void ipgui_style_apply_filled_circle(
    const ipgui_style_t * style, ipgui_filled_circle_style_t * out);

__IPGUI_API__ void ipgui_style_apply_text(
    const ipgui_style_t * style, ipgui_font_style_t * out);

__IPGUI_API__ void ipgui_style_apply_text_shadow(
    const ipgui_style_t * style, ipgui_text_shadow_style_t * out);

#ifdef __cplusplus
}
#endif

#endif
