#include "ipgui_style.h"
#include "ipgui_memory.h"

#define STYLE_DEF_OPACITY       255

static ipgui_style_item_t * style_find_item(ipgui_style_t * style,
                                            ipgui_style_prop_t prop)
{
    u32_t i;

    if (!style || !style->items)
        return (ipgui_style_item_t *)0;

    for (i = 0; i < style->count; i++) {
        if (style->items[i].props == prop)
            return &style->items[i];
    }
    return (ipgui_style_item_t *)0;
}

static ipgui_coord_t style_val_or(const ipgui_style_t * style,
                                  ipgui_style_prop_t prop,
                                  ipgui_coord_t def)
{
    ipgui_style_val_t v;

    if (ipgui_style_get(style, prop, &v))
        return v.val1;
    return def;
}

static u8_t style_opacity_or(const ipgui_style_t * style,
                             ipgui_style_prop_t prop)
{
    ipgui_style_val_t v;

    if (ipgui_style_get(style, prop, &v))
        return v.val2;
    return STYLE_DEF_OPACITY;
}

static ipgui_blend_mode_t style_blend_or(const ipgui_style_t * style,
                                         ipgui_style_prop_t prop)
{
    ipgui_style_val_t v;

    if (ipgui_style_get(style, prop, &v))
        return v.blend_mode;
    return IPGUI_BLEND_NORMAL;
}

static ipgui_line_cap_t style_line_cap_or(const ipgui_style_t * style,
                                          ipgui_style_prop_t prop)
{
    ipgui_style_val_t v;

    if (ipgui_style_get(style, prop, &v))
        return v.line_cap;
    return IPGUI_LINE_CAP_BUTT;
}

static ipgui_arc_endpoint_type_t style_arc_endpoint_or(const ipgui_style_t * style,
                                                       ipgui_style_prop_t prop)
{
    ipgui_style_val_t v;

    if (ipgui_style_get(style, prop, &v))
        return v.arc_endpoint;
    return IPGUI_ARC_ENDPOINT_TYPE_BUTT;
}

static u16_t style_u16_or(const ipgui_style_t * style,
                          ipgui_style_prop_t prop,
                          u16_t def)
{
    ipgui_style_val_t v;

    if (ipgui_style_get(style, prop, &v))
        return v.val3;
    return def;
}

/* 按 paint_type 组装画刷：类型决定读颜色、渐变还是图片 */
static void style_apply_paint(const ipgui_style_t * style,
                              ipgui_style_prop_t type_prop,
                              ipgui_style_prop_t color_prop,
                              ipgui_style_prop_t grad_prop,
                              ipgui_style_prop_t image_prop,
                              ipgui_paint_t * paint)
{
    ipgui_style_val_t v;

    if (ipgui_style_get(style, type_prop, &v))
        paint->type = v.paint_type;

    switch (paint->type) {
    case IPGUI_PAINT_GRADIENT:
        if (ipgui_style_get(style, grad_prop, &v) && v.grad_src)
            paint->src.grad_src = *v.grad_src;
        break;

    case IPGUI_PAINT_IMAGE:
        if (ipgui_style_get(style, image_prop, &v) && v.image_src)
            paint->src.image_src = *v.image_src;
        break;

    case IPGUI_PAINT_COLOR:
    default:
        if (ipgui_style_get(style, color_prop, &v))
            paint->src.color = v.color;
        break;
    }
}

__IPGUI_API__ void ipgui_style_init(ipgui_style_t * style,
                                    ipgui_style_item_t * items, u32_t capacity)
{
    if (!style)
        return;

    style->items    = items;
    style->count    = 0;
    style->capacity = items ? capacity : 0;
}

__IPGUI_API__ void ipgui_style_clear(ipgui_style_t * style)
{
    if (!style)
        return;

    style->count = 0;
}

__IPGUI_API__ ipgui_err_t ipgui_style_copy(ipgui_style_t * dst,
                                           const ipgui_style_t * src)
{
    u32_t i;

    if (!dst || !src)
        return IPGUI_ERR_PARAM;

    if (dst == src)
        return IPGUI_ERR_OK;

    if (src->count > dst->capacity)
        return IPGUI_ERR_OVERFLOW;

    if (src->count && !dst->items)
        return IPGUI_ERR_OVERFLOW;

    for (i = 0; i < src->count; i++)
        dst->items[i] = src->items[i];

    dst->count = src->count;
    return IPGUI_ERR_OK;
}

__IPGUI_API__ ipgui_err_t ipgui_style_merge(ipgui_style_t * dst,
                                            const ipgui_style_t * src)
{
    u32_t i;
    u32_t n;
    ipgui_err_t err;

    if (!dst || !src)
        return IPGUI_ERR_PARAM;

    n = src->count;
    if (n && !src->items)
        return IPGUI_ERR_PARAM;

    for (i = 0; i < n; i++) {
        ipgui_style_prop_t prop = src->items[i].props;

        if (ipgui_style_has(dst, prop))
            continue;

        err = ipgui_style_set(dst, prop, src->items[i].vals);
        if (err != IPGUI_ERR_OK)
            return err;
    }

    return IPGUI_ERR_OK;
}

/* 属性读写 */
__IPGUI_API__ s32_t ipgui_style_has(const ipgui_style_t * style,
                                    ipgui_style_prop_t prop)
{
    return ipgui_style_get(style, prop, (ipgui_style_val_t *)0) ? 1 : 0;
}

__IPGUI_API__ s32_t ipgui_style_get(const ipgui_style_t * style,
                                    ipgui_style_prop_t prop,
                                    ipgui_style_val_t * out)
{
    u32_t i;

    if (!style || !style->items)
        return 0;

    for (i = 0; i < style->count; i++) {
        if (style->items[i].props == prop) {
            if (out)
                *out = style->items[i].vals;
            return 1;
        }
    }
    return 0;
}

__IPGUI_API__ ipgui_err_t ipgui_style_set(ipgui_style_t * style,
                                          ipgui_style_prop_t prop,
                                          ipgui_style_val_t vals)
{
    ipgui_style_item_t * item;

    if (!style || prop >= IPGUI_STYLE_PROP_MAX)
        return IPGUI_ERR_PARAM;

    item = style_find_item(style, prop);
    if (item) {
        item->vals = vals;
        return IPGUI_ERR_OK;
    }

    if (!style->items || style->count >= style->capacity)
        return IPGUI_ERR_OVERFLOW;

    style->items[style->count].props = prop;
    style->items[style->count].vals  = vals;
    style->count++;
    return IPGUI_ERR_OK;
}

/*
 * 每个属性一个 setter：属性 ID 固定，参数类型就是 gfx 中对应字段的类型。
 * 实现只有“选 union 成员 + 写属性”两件事，用宏消掉重复。
 */
#define STYLE_SETTER(name, prop, member, type)                          \
    __IPGUI_API__ ipgui_err_t name(ipgui_style_t * style, type val)     \
    {                                                                   \
        ipgui_style_val_t v = {0};                                      \
                                                                        \
        v.member = val;                                                 \
        return ipgui_style_set(style, prop, v);                         \
    }

/* box shape */
STYLE_SETTER(ipgui_style_set_box_left_padding,        IPGUI_BOX_LEFT_PADDING,        val1, ipgui_coord_t)
STYLE_SETTER(ipgui_style_set_box_right_padding,       IPGUI_BOX_RIGHT_PADDING,       val1, ipgui_coord_t)
STYLE_SETTER(ipgui_style_set_box_top_padding,         IPGUI_BOX_TOP_PADDING,         val1, ipgui_coord_t)
STYLE_SETTER(ipgui_style_set_box_bottom_padding,      IPGUI_BOX_BOTTOM_PADDING,      val1, ipgui_coord_t)
STYLE_SETTER(ipgui_style_set_box_left_top_radius,     IPGUI_BOX_LEFT_TOP_RADIUS,     val1, ipgui_coord_t)
STYLE_SETTER(ipgui_style_set_box_left_bottom_radius,  IPGUI_BOX_LEFT_BOTTOM_RADIUS,  val1, ipgui_coord_t)
STYLE_SETTER(ipgui_style_set_box_right_top_radius,    IPGUI_BOX_RIGHT_TOP_RADIUS,    val1, ipgui_coord_t)
STYLE_SETTER(ipgui_style_set_box_right_bottom_radius, IPGUI_BOX_RIGHT_BOTTOM_RADIUS, val1, ipgui_coord_t)

/* box background */
STYLE_SETTER(ipgui_style_set_box_bg_paint_type, IPGUI_BOX_BG_PAINT_TYPE, paint_type, ipgui_paint_type_t)
STYLE_SETTER(ipgui_style_set_box_bg_opacity,    IPGUI_BOX_BG_OPACITY,    val2,       u8_t)
STYLE_SETTER(ipgui_style_set_box_bg_blend_mode, IPGUI_BOX_BG_BLEND_MODE, blend_mode, ipgui_blend_mode_t)
STYLE_SETTER(ipgui_style_set_box_bg_color,      IPGUI_BOX_BG_COLOR,      color,      ipgui_color_t)
STYLE_SETTER(ipgui_style_set_box_bg_grad,       IPGUI_BOX_BG_GRAD_COLOR, grad_src,   ipgui_grad_src_t *)
STYLE_SETTER(ipgui_style_set_box_bg_image,      IPGUI_BOX_BG_IMAGE,      image_src,  ipgui_image_src_t *)

/* box border */
STYLE_SETTER(ipgui_style_set_box_border_paint_type, IPGUI_BOX_BORDER_PAINT_TYPE, paint_type, ipgui_paint_type_t)
STYLE_SETTER(ipgui_style_set_box_border_opacity,    IPGUI_BOX_BORDER_OPACITY,    val2,       u8_t)
STYLE_SETTER(ipgui_style_set_box_border_blend_mode, IPGUI_BOX_BORDER_BLEND_MODE, blend_mode, ipgui_blend_mode_t)
STYLE_SETTER(ipgui_style_set_box_border_color,      IPGUI_BOX_BORDER_COLOR,      color,      ipgui_color_t)
STYLE_SETTER(ipgui_style_set_box_border_grad,       IPGUI_BOX_BORDER_GRAD_COLOR, grad_src,   ipgui_grad_src_t *)
STYLE_SETTER(ipgui_style_set_box_border_image,      IPGUI_BOX_BORDER_IMAGE,      image_src,  ipgui_image_src_t *)
STYLE_SETTER(ipgui_style_set_box_border_width,      IPGUI_BOX_BORDER_WIDTH,      val1,       ipgui_coord_t)

/* box outer shadow */
STYLE_SETTER(ipgui_style_set_box_shadow_paint_type, IPGUI_BOX_SHADOW_PAINT_TYPE, paint_type, ipgui_paint_type_t)
STYLE_SETTER(ipgui_style_set_box_shadow_opacity,    IPGUI_BOX_SHADOW_OPACITY,    val2,       u8_t)
STYLE_SETTER(ipgui_style_set_box_shadow_blend_mode, IPGUI_BOX_SHADOW_BLEND_MODE, blend_mode, ipgui_blend_mode_t)
STYLE_SETTER(ipgui_style_set_box_shadow_blur,       IPGUI_BOX_SHADOW_BLUR,       val1,       ipgui_coord_t)
STYLE_SETTER(ipgui_style_set_box_shadow_spread,     IPGUI_BOX_SHADOW_SPREAD,     val1,       ipgui_coord_t)
STYLE_SETTER(ipgui_style_set_box_shadow_offset_x,   IPGUI_BOX_SHADOW_OFFSET_X,   val1,       ipgui_coord_t)
STYLE_SETTER(ipgui_style_set_box_shadow_offset_y,   IPGUI_BOX_SHADOW_OFFSET_Y,   val1,       ipgui_coord_t)
STYLE_SETTER(ipgui_style_set_box_shadow_color,      IPGUI_BOX_SHADOW_COLOR,      color,      ipgui_color_t)
STYLE_SETTER(ipgui_style_set_box_shadow_grad,       IPGUI_BOX_SHADOW_GRAD_COLOR, grad_src,   ipgui_grad_src_t *)
STYLE_SETTER(ipgui_style_set_box_shadow_image,      IPGUI_BOX_SHADOW_IMAGE,      image_src,  ipgui_image_src_t *)

/* arc */
STYLE_SETTER(ipgui_style_set_arc_paint_type, IPGUI_ARC_PAINT_TYPE, paint_type,   ipgui_paint_type_t)
STYLE_SETTER(ipgui_style_set_arc_opacity,    IPGUI_ARC_OPACITY,    val2,         u8_t)
STYLE_SETTER(ipgui_style_set_arc_blend_mode, IPGUI_ARC_BLEND_MODE, blend_mode,   ipgui_blend_mode_t)
STYLE_SETTER(ipgui_style_set_arc_color,      IPGUI_ARC_COLOR,      color,        ipgui_color_t)
STYLE_SETTER(ipgui_style_set_arc_grad,       IPGUI_ARC_GRAD_COLOR, grad_src,     ipgui_grad_src_t *)
STYLE_SETTER(ipgui_style_set_arc_image,      IPGUI_ARC_IMAGE,      image_src,    ipgui_image_src_t *)
STYLE_SETTER(ipgui_style_set_arc_sep_type,   IPGUI_ARC_SEP_TYPE,   arc_endpoint, ipgui_arc_endpoint_type_t)
STYLE_SETTER(ipgui_style_set_arc_eep_type,   IPGUI_ARC_EEP_STYLE,  arc_endpoint, ipgui_arc_endpoint_type_t)

/* line */
STYLE_SETTER(ipgui_style_set_line_paint_type, IPGUI_LINE_PAINT_TYPE, paint_type, ipgui_paint_type_t)
STYLE_SETTER(ipgui_style_set_line_opacity,    IPGUI_LINE_OPACITY,    val2,       u8_t)
STYLE_SETTER(ipgui_style_set_line_blend_mode, IPGUI_LINE_BLEND_MODE, blend_mode, ipgui_blend_mode_t)
STYLE_SETTER(ipgui_style_set_line_color,      IPGUI_LINE_COLOR,      color,      ipgui_color_t)
STYLE_SETTER(ipgui_style_set_line_grad,       IPGUI_LINE_GRAD_COLOR, grad_src,   ipgui_grad_src_t *)
STYLE_SETTER(ipgui_style_set_line_image,      IPGUI_LINE_IMAGE,      image_src,  ipgui_image_src_t *)
STYLE_SETTER(ipgui_style_set_line_cap,        IPGUI_LINE_CAP,        line_cap,   ipgui_line_cap_t)
STYLE_SETTER(ipgui_style_set_line_width,      IPGUI_LINE_WIDTH,      val1,       ipgui_coord_t)

/* triangle */
STYLE_SETTER(ipgui_style_set_triangle_paint_type, IPGUI_TRIANGLE_PAINT_TYPE, paint_type, ipgui_paint_type_t)
STYLE_SETTER(ipgui_style_set_triangle_opacity,    IPGUI_TRIANGLE_OPACITY,    val2,       u8_t)
STYLE_SETTER(ipgui_style_set_triangle_blend_mode, IPGUI_TRIANGLE_BLEND_MODE, blend_mode, ipgui_blend_mode_t)
STYLE_SETTER(ipgui_style_set_triangle_color,      IPGUI_TRIANGLE_COLOR,      color,      ipgui_color_t)
STYLE_SETTER(ipgui_style_set_triangle_grad,       IPGUI_TRIANGLE_GRAD_COLOR, grad_src,   ipgui_grad_src_t *)
STYLE_SETTER(ipgui_style_set_triangle_image,      IPGUI_TRIANGLE_IMAGE,      image_src,  ipgui_image_src_t *)

/* image */
STYLE_SETTER(ipgui_style_set_image_opacity,    IPGUI_IMAGE_OPACITY,    val2,       u8_t)
STYLE_SETTER(ipgui_style_set_image_blend_mode, IPGUI_IMAGE_BLEND_MODE, blend_mode, ipgui_blend_mode_t)

/* icon */
STYLE_SETTER(ipgui_style_set_icon_paint_type, IPGUI_ICON_PAINT_TYPE, paint_type, ipgui_paint_type_t)
STYLE_SETTER(ipgui_style_set_icon_opacity,    IPGUI_ICON_OPACITY,    val2,       u8_t)
STYLE_SETTER(ipgui_style_set_icon_blend_mode, IPGUI_ICON_BLEND_MODE, blend_mode, ipgui_blend_mode_t)
STYLE_SETTER(ipgui_style_set_icon_color,      IPGUI_ICON_COLOR,      color,      ipgui_color_t)
STYLE_SETTER(ipgui_style_set_icon_grad,       IPGUI_ICON_GRAD_COLOR, grad_src,   ipgui_grad_src_t *)
STYLE_SETTER(ipgui_style_set_icon_image,      IPGUI_ICON_IMAGE,      image_src,  ipgui_image_src_t *)

/* filled circle */
STYLE_SETTER(ipgui_style_set_filled_circle_paint_type, IPGUI_FILLED_CIRCLE_PAINT_TYPE, paint_type, ipgui_paint_type_t)
STYLE_SETTER(ipgui_style_set_filled_circle_opacity,    IPGUI_FILLED_CIRCLE_OPACITY,    val2,       u8_t)
STYLE_SETTER(ipgui_style_set_filled_circle_blend_mode, IPGUI_FILLED_CIRCLE_BLEND_MODE, blend_mode, ipgui_blend_mode_t)
STYLE_SETTER(ipgui_style_set_filled_circle_color,      IPGUI_FILLED_CIRCLE_COLOR,      color,      ipgui_color_t)
STYLE_SETTER(ipgui_style_set_filled_circle_grad,       IPGUI_FILLED_CIRCLE_GRAD_COLOR, grad_src,   ipgui_grad_src_t *)
STYLE_SETTER(ipgui_style_set_filled_circle_image,      IPGUI_FILLED_CIRCLE_IMAGE,      image_src,  ipgui_image_src_t *)

/* text */
STYLE_SETTER(ipgui_style_set_text_font,         IPGUI_TEXT_FONT,         font,       const ipgui_font_t *)
STYLE_SETTER(ipgui_style_set_text_paint_type,   IPGUI_TEXT_PAINT_TYPE,   paint_type, ipgui_paint_type_t)
STYLE_SETTER(ipgui_style_set_text_opacity,      IPGUI_TEXT_OPACITY,      val2,       u8_t)
STYLE_SETTER(ipgui_style_set_text_line_spacing, IPGUI_TEXT_LINE_SPACING, val3,       u16_t)
STYLE_SETTER(ipgui_style_set_text_blend_mode,   IPGUI_TEXT_BLEND_MODE,   blend_mode, ipgui_blend_mode_t)
STYLE_SETTER(ipgui_style_set_text_color,        IPGUI_TEXT_COLOR,        color,      ipgui_color_t)
STYLE_SETTER(ipgui_style_set_text_grad,         IPGUI_TEXT_GRAD_COLOR,   grad_src,   ipgui_grad_src_t *)
STYLE_SETTER(ipgui_style_set_text_image,        IPGUI_TEXT_IMAGE,        image_src,  ipgui_image_src_t *)

/* text shadow */
STYLE_SETTER(ipgui_style_set_text_shadow_color,      IPGUI_TEXT_SHADOW_COLOR,      color,          ipgui_color_t)
STYLE_SETTER(ipgui_style_set_text_shadow_opacity,    IPGUI_TEXT_SHADOW_OPACITY,    val2,           u8_t)
STYLE_SETTER(ipgui_style_set_text_shadow_blur,       IPGUI_TEXT_SHADOW_BLUR,       val1,           ipgui_coord_t)
STYLE_SETTER(ipgui_style_set_text_shadow_offset_x,   IPGUI_TEXT_SHADOW_OFFSET_X,   val1,           ipgui_coord_t)
STYLE_SETTER(ipgui_style_set_text_shadow_offset_y,   IPGUI_TEXT_SHADOW_OFFSET_Y,   val1,           ipgui_coord_t)
STYLE_SETTER(ipgui_style_set_text_shadow_quality,    IPGUI_TEXT_SHADOW_QUALITY,    shadow_quality, ipgui_text_shadow_quality_t)
STYLE_SETTER(ipgui_style_set_text_shadow_blend_mode, IPGUI_TEXT_SHADOW_BLEND_MODE, blend_mode,     ipgui_blend_mode_t)

#undef STYLE_SETTER

__IPGUI_API__ s32_t ipgui_style_remove(ipgui_style_t * style,
                                       ipgui_style_prop_t prop)
{
    u32_t i;
    u32_t j;

    if (!style || !style->items)
        return 0;

    for (i = 0; i < style->count; i++) {
        if (style->items[i].props != prop)
            continue;

        for (j = i; j + 1 < style->count; j++)
            style->items[j] = style->items[j + 1];

        style->count--;
        return 1;
    }
    return 0;
}

__IPGUI_API__ void ipgui_style_apply_box_shape(const ipgui_style_t * style,
                                               ipgui_box_style_t * out)
{
    if (!out)
        return;

    ipgui_memset_0(out, (u32_t)sizeof(*out));

    out->left_padding        = style_val_or(style, IPGUI_BOX_LEFT_PADDING, 0);
    out->right_padding       = style_val_or(style, IPGUI_BOX_RIGHT_PADDING, 0);
    out->top_padding         = style_val_or(style, IPGUI_BOX_TOP_PADDING, 0);
    out->bottom_padding      = style_val_or(style, IPGUI_BOX_BOTTOM_PADDING, 0);
    out->left_top_radius     = style_val_or(style, IPGUI_BOX_LEFT_TOP_RADIUS, 0);
    out->left_bottom_radius  = style_val_or(style, IPGUI_BOX_LEFT_BOTTOM_RADIUS, 0);
    out->right_top_radius    = style_val_or(style, IPGUI_BOX_RIGHT_TOP_RADIUS, 0);
    out->right_bottom_radius = style_val_or(style, IPGUI_BOX_RIGHT_BOTTOM_RADIUS, 0);
}

__IPGUI_API__ void ipgui_style_apply_box_bg(const ipgui_style_t * style,
                                            ipgui_box_bg_style_t * out)
{
    if (!out)
        return;

    ipgui_memset_0(out, (u32_t)sizeof(*out));

    out->opacity    = style_opacity_or(style, IPGUI_BOX_BG_OPACITY);
    out->blend_mode = style_blend_or(style, IPGUI_BOX_BG_BLEND_MODE);

    style_apply_paint(style,
                      IPGUI_BOX_BG_PAINT_TYPE,
                      IPGUI_BOX_BG_COLOR,
                      IPGUI_BOX_BG_GRAD_COLOR,
                      IPGUI_BOX_BG_IMAGE,
                      &out->paint);
}

__IPGUI_API__ void ipgui_style_apply_box_border(const ipgui_style_t * style,
                                                ipgui_box_border_style_t * out)
{
    if (!out)
        return;

    ipgui_memset_0(out, (u32_t)sizeof(*out));

    out->opacity    = style_opacity_or(style, IPGUI_BOX_BORDER_OPACITY);
    out->blend_mode = style_blend_or(style, IPGUI_BOX_BORDER_BLEND_MODE);
    out->width      = style_val_or(style, IPGUI_BOX_BORDER_WIDTH, 0);

    style_apply_paint(style,
                      IPGUI_BOX_BORDER_PAINT_TYPE,
                      IPGUI_BOX_BORDER_COLOR,
                      IPGUI_BOX_BORDER_GRAD_COLOR,
                      IPGUI_BOX_BORDER_IMAGE,
                      &out->paint);
}

__IPGUI_API__ void ipgui_style_apply_box_shadow(const ipgui_style_t * style,
                                                ipgui_box_outer_shadow_style_t * out)
{
    if (!out)
        return;

    ipgui_memset_0(out, (u32_t)sizeof(*out));

    out->opacity    = style_opacity_or(style, IPGUI_BOX_SHADOW_OPACITY);
    out->blend_mode = style_blend_or(style, IPGUI_BOX_SHADOW_BLEND_MODE);
    out->blur       = style_val_or(style, IPGUI_BOX_SHADOW_BLUR, 0);
    out->spread     = style_val_or(style, IPGUI_BOX_SHADOW_SPREAD, 0);
    out->offset_x   = style_val_or(style, IPGUI_BOX_SHADOW_OFFSET_X, 0);
    out->offset_y   = style_val_or(style, IPGUI_BOX_SHADOW_OFFSET_Y, 0);

    style_apply_paint(style,
                      IPGUI_BOX_SHADOW_PAINT_TYPE,
                      IPGUI_BOX_SHADOW_COLOR,
                      IPGUI_BOX_SHADOW_GRAD_COLOR,
                      IPGUI_BOX_SHADOW_IMAGE,
                      &out->paint);
}

__IPGUI_API__ void ipgui_style_apply_arc(const ipgui_style_t * style,
                                         ipgui_arc_style_t * out)
{
    if (!out)
        return;

    ipgui_memset_0(out, (u32_t)sizeof(*out));

    out->opacity    = style_opacity_or(style, IPGUI_ARC_OPACITY);
    out->blend_mode = style_blend_or(style, IPGUI_ARC_BLEND_MODE);
    out->sep_type   = style_arc_endpoint_or(style, IPGUI_ARC_SEP_TYPE);
    out->eep_type   = style_arc_endpoint_or(style, IPGUI_ARC_EEP_STYLE);

    style_apply_paint(style,
                      IPGUI_ARC_PAINT_TYPE,
                      IPGUI_ARC_COLOR,
                      IPGUI_ARC_GRAD_COLOR,
                      IPGUI_ARC_IMAGE,
                      &out->paint);
}

__IPGUI_API__ void ipgui_style_apply_line(const ipgui_style_t * style,
                                          ipgui_line_style_t * out)
{
    if (!out)
        return;

    ipgui_memset_0(out, (u32_t)sizeof(*out));

    out->width      = style_val_or(style, IPGUI_LINE_WIDTH, 0);
    out->cap        = style_line_cap_or(style, IPGUI_LINE_CAP);
    out->opacity    = style_opacity_or(style, IPGUI_LINE_OPACITY);
    out->blend_mode = style_blend_or(style, IPGUI_LINE_BLEND_MODE);

    style_apply_paint(style,
                      IPGUI_LINE_PAINT_TYPE,
                      IPGUI_LINE_COLOR,
                      IPGUI_LINE_GRAD_COLOR,
                      IPGUI_LINE_IMAGE,
                      &out->paint);
}

__IPGUI_API__ void ipgui_style_apply_triangle(const ipgui_style_t * style,
                                              ipgui_triangle_style_t * out)
{
    if (!out)
        return;

    ipgui_memset_0(out, (u32_t)sizeof(*out));

    out->opacity    = style_opacity_or(style, IPGUI_TRIANGLE_OPACITY);
    out->blend_mode = style_blend_or(style, IPGUI_TRIANGLE_BLEND_MODE);

    style_apply_paint(style,
                      IPGUI_TRIANGLE_PAINT_TYPE,
                      IPGUI_TRIANGLE_COLOR,
                      IPGUI_TRIANGLE_GRAD_COLOR,
                      IPGUI_TRIANGLE_IMAGE,
                      &out->paint);
}

__IPGUI_API__ void ipgui_style_apply_image(const ipgui_style_t * style,
                                           ipgui_image_draw_style_t * out)
{
    if (!out)
        return;

    ipgui_memset_0(out, (u32_t)sizeof(*out));

    out->opacity    = style_opacity_or(style, IPGUI_IMAGE_OPACITY);
    out->blend_mode = style_blend_or(style, IPGUI_IMAGE_BLEND_MODE);
}

__IPGUI_API__ void ipgui_style_apply_icon(const ipgui_style_t * style,
                                          ipgui_draw_icon_style_t * out)
{
    if (!out)
        return;

    ipgui_memset_0(out, (u32_t)sizeof(*out));

    out->opacity    = style_opacity_or(style, IPGUI_ICON_OPACITY);
    out->blend_mode = style_blend_or(style, IPGUI_ICON_BLEND_MODE);

    style_apply_paint(style,
                      IPGUI_ICON_PAINT_TYPE,
                      IPGUI_ICON_COLOR,
                      IPGUI_ICON_GRAD_COLOR,
                      IPGUI_ICON_IMAGE,
                      &out->paint);
}

__IPGUI_API__ void ipgui_style_apply_filled_circle(const ipgui_style_t * style,
                                                   ipgui_filled_circle_style_t * out)
{
    if (!out)
        return;

    ipgui_memset_0(out, (u32_t)sizeof(*out));

    out->opacity    = style_opacity_or(style, IPGUI_FILLED_CIRCLE_OPACITY);
    out->blend_mode = style_blend_or(style, IPGUI_FILLED_CIRCLE_BLEND_MODE);

    style_apply_paint(style,
                      IPGUI_FILLED_CIRCLE_PAINT_TYPE,
                      IPGUI_FILLED_CIRCLE_COLOR,
                      IPGUI_FILLED_CIRCLE_GRAD_COLOR,
                      IPGUI_FILLED_CIRCLE_IMAGE,
                      &out->paint);
}

__IPGUI_API__ void ipgui_style_apply_text(const ipgui_style_t * style,
                                          ipgui_font_style_t * out)
{
    ipgui_style_val_t v;

    if (!out)
        return;

    ipgui_memset_0(out, (u32_t)sizeof(*out));

    if (ipgui_style_get(style, IPGUI_TEXT_FONT, &v))
        out->font = v.font;

    out->opacity      = style_opacity_or(style, IPGUI_TEXT_OPACITY);
    out->line_spacing = style_u16_or(style, IPGUI_TEXT_LINE_SPACING, 0);
    out->blend_mode   = style_blend_or(style, IPGUI_TEXT_BLEND_MODE);

    style_apply_paint(style,
                      IPGUI_TEXT_PAINT_TYPE,
                      IPGUI_TEXT_COLOR,
                      IPGUI_TEXT_GRAD_COLOR,
                      IPGUI_TEXT_IMAGE,
                      &out->paint);
}

__IPGUI_API__ void ipgui_style_apply_text_shadow(const ipgui_style_t * style,
                                                 ipgui_text_shadow_style_t * out)
{
    ipgui_style_val_t v;

    if (!out)
        return;

    ipgui_memset_0(out, (u32_t)sizeof(*out));

    if (ipgui_style_get(style, IPGUI_TEXT_SHADOW_COLOR, &v))
        out->color = v.color;

    out->opacity    = style_opacity_or(style, IPGUI_TEXT_SHADOW_OPACITY);
    out->blur       = style_val_or(style, IPGUI_TEXT_SHADOW_BLUR, 0);
    out->offset_x   = style_val_or(style, IPGUI_TEXT_SHADOW_OFFSET_X, 0);
    out->offset_y   = style_val_or(style, IPGUI_TEXT_SHADOW_OFFSET_Y, 0);
    out->blend_mode = style_blend_or(style, IPGUI_TEXT_SHADOW_BLEND_MODE);

    if (ipgui_style_get(style, IPGUI_TEXT_SHADOW_QUALITY, &v))
        out->quality = v.shadow_quality;
}
