#ifndef IPGUI_WIDGET_STYLE_H
#define IPGUI_WIDGET_STYLE_H

#ifdef __cplusplus
extern "C" {
#endif

#include "ipgui_style.h"

#ifndef IPGUI_WIDGET_TYPEDEF_DEFINED
#define IPGUI_WIDGET_TYPEDEF_DEFINED
typedef struct ipgui_widget ipgui_widget_t;
#endif

/*
 * 控件样式系统
 *
 * 样式字段保存在 ipgui_widget_t 中，父链沿控件树 link.parent 向上查找。
 * 逐属性解析优先级（从高到低）：
 *   1. 当前控件匹配当前 state 的绑定样式
 *   2. 当前控件 style（基础样式）
 *   3. 当前控件 state_mask 为 0 的基础绑定样式
 *   4. 父链就近的可继承属性（仅文字环境类属性）
 *   5. 全局主题绑定表
 *   6. ipgui_style_prop_default() 默认值
 *
 * 最简用法：
 *   ipgui_style_init(&style, items, 4);
 *   ipgui_style_set_arc_color(&style, color);
 *   ipgui_widget_style_set(widget, &style);
 *
 *   // 渲染回调内
 *   ipgui_arc_style_t st;
 *   ipgui_widget_style_apply_arc(widget, IPGUI_WIDGET_SLOT_MAIN, &st);
 *
 * 所有权与刷新：
 *   - style / items / 绑定表 / 主题表由调用者持有，生命周期必须覆盖控件使用期；
 *   - set / state 变化会自动 mark_dirty；直接改样式内容后需自行 mark_dirty；
 *   - 切换主题会自动标记主屏幕整屏重绘。
 */

/* 槽位：控件内部的绘制分区 */
typedef enum {
    IPGUI_WIDGET_SLOT_MAIN = 0,    /* 控件主体；不关心分区时用这个 */
    IPGUI_WIDGET_SLOT_BG,          /* 背景 */
    IPGUI_WIDGET_SLOT_BORDER,      /* 边框 */
    IPGUI_WIDGET_SLOT_TEXT,        /* 文字 */
    IPGUI_WIDGET_SLOT_ICON,        /* 图标 */
    IPGUI_WIDGET_SLOT_TRACK,       /* 轨道 */
    IPGUI_WIDGET_SLOT_PROGRESS,    /* 进度/前景 */
    IPGUI_WIDGET_SLOT_USER = 16,   /* 控件自定义槽位起始值 */
    IPGUI_WIDGET_SLOT_ANY = 0xFFFF /* 通配：匹配该控件的任意槽位 */
} ipgui_widget_slot_t;

/* 状态位掩码，可同时置多个位；0 表示不激活任何状态，对应基础样式 */
typedef enum {
    IPGUI_WIDGET_STATE_NORMAL   = 0x0000, /* state 位全 0，等价于使用基础样式 */
    IPGUI_WIDGET_STATE_PRESSED  = 0x0001,
    IPGUI_WIDGET_STATE_FOCUSED  = 0x0002,
    IPGUI_WIDGET_STATE_DISABLED = 0x0004,
    IPGUI_WIDGET_STATE_CHECKED  = 0x0008,
    IPGUI_WIDGET_STATE_SELECTED = 0x0010,
} ipgui_widget_state_t;

/*
 * 绑定项匹配规则：
 *   - slot 必须等于当前槽位，或为 IPGUI_WIDGET_SLOT_ANY；
 *   - 当前 state 必须包含 state_mask 的全部位；
 *   - 多个绑定命中时：状态位数多 > 固定状态优先级 > 精确槽位 > 表顺序靠前；
 *   - 固定状态优先级：DISABLED > PRESSED > FOCUSED > CHECKED > SELECTED；
 *   - state_mask 为 0 表示基础绑定，不参与组合状态优先级。
 */
typedef struct {
    ipgui_widget_slot_t  slot;
    ipgui_widget_state_t state_mask;
    const ipgui_style_t *style;
} ipgui_widget_style_binding_t;

/* 绑定项初始化宏 */
#define IPGUI_WIDGET_STYLE_BIND(slot_, states_, style_)                  \
    { .slot       = (ipgui_widget_slot_t)(slot_),                        \
      .state_mask = (ipgui_widget_state_t)(states_),                     \
      .style      = (style_) }

/* 绑定表数组长度（用于 ipgui_widget_style_set_bindings） */
#define IPGUI_WIDGET_STYLE_BINDINGS_COUNT(arr_) \
    ((u16_t)(sizeof(arr_) / sizeof((arr_)[0])))

/* 主题 = 一套按 slot/state 索引的全局默认绑定表 */
typedef struct {
    const ipgui_widget_style_binding_t *bindings;
    u16_t                               binding_num;
} ipgui_widget_style_theme_t;

/* 主题表初始化宏（要求 bindings 是数组） */
#define IPGUI_WIDGET_STYLE_THEME_INIT(arr_)                             \
    { (arr_), IPGUI_WIDGET_STYLE_BINDINGS_COUNT(arr_) }

/* ---------------- 控件样式设置 ---------------- */

/* 设置控件基础样式，传 NULL 清除 */
__IPGUI_API__ void ipgui_widget_style_set(
    ipgui_widget_t      * widget,
    const ipgui_style_t * style);

/* 设置控件绑定表（slot/state → style） */
__IPGUI_API__ void ipgui_widget_style_set_bindings(
    ipgui_widget_t                     * widget,
    const ipgui_widget_style_binding_t * bindings,
    u16_t                                binding_num);

/* 设置 / 置位 / 清除状态，状态变化时自动标脏 */
__IPGUI_API__ void ipgui_widget_style_set_state(
    ipgui_widget_t      * widget,
    ipgui_widget_state_t  state);

__IPGUI_API__ void ipgui_widget_style_add_state(
    ipgui_widget_t      * widget,
    ipgui_widget_state_t  state);

__IPGUI_API__ void ipgui_widget_style_remove_state(
    ipgui_widget_t      * widget,
    ipgui_widget_state_t  state);

/* ---------------- 属性解析（控件作者使用） ---------------- */

/* 返回 1 表示来自显式样式层，0 表示回退到默认值；out 总是被填写 */
__IPGUI_API__ s32_t ipgui_widget_style_get_prop(
    const ipgui_widget_t * widget,
    ipgui_widget_slot_t    slot,
    ipgui_style_prop_t     prop,
    ipgui_style_val_t    * out);

/* ---------------- 生成绘制参数（控件 render 内使用，out 为空直接返回） ---------------- */

__IPGUI_API__ void ipgui_widget_style_apply_box_shape(
    const ipgui_widget_t * widget, ipgui_widget_slot_t slot,
    ipgui_box_style_t * out);

__IPGUI_API__ void ipgui_widget_style_apply_box_bg(
    const ipgui_widget_t * widget, ipgui_widget_slot_t slot,
    ipgui_box_bg_style_t * out);

__IPGUI_API__ void ipgui_widget_style_apply_box_border(
    const ipgui_widget_t * widget, ipgui_widget_slot_t slot,
    ipgui_box_border_style_t * out);

__IPGUI_API__ void ipgui_widget_style_apply_box_shadow(
    const ipgui_widget_t * widget, ipgui_widget_slot_t slot,
    ipgui_box_outer_shadow_style_t * out);

__IPGUI_API__ void ipgui_widget_style_apply_arc(
    const ipgui_widget_t * widget, ipgui_widget_slot_t slot,
    ipgui_arc_style_t * out);

__IPGUI_API__ void ipgui_widget_style_apply_line(
    const ipgui_widget_t * widget, ipgui_widget_slot_t slot,
    ipgui_line_style_t * out);

__IPGUI_API__ void ipgui_widget_style_apply_triangle(
    const ipgui_widget_t * widget, ipgui_widget_slot_t slot,
    ipgui_triangle_style_t * out);

__IPGUI_API__ void ipgui_widget_style_apply_image(
    const ipgui_widget_t * widget, ipgui_widget_slot_t slot,
    ipgui_image_draw_style_t * out);

__IPGUI_API__ void ipgui_widget_style_apply_icon(
    const ipgui_widget_t * widget, ipgui_widget_slot_t slot,
    ipgui_draw_icon_style_t * out);

__IPGUI_API__ void ipgui_widget_style_apply_filled_circle(
    const ipgui_widget_t * widget, ipgui_widget_slot_t slot,
    ipgui_filled_circle_style_t * out);

__IPGUI_API__ void ipgui_widget_style_apply_text(
    const ipgui_widget_t * widget, ipgui_widget_slot_t slot,
    ipgui_font_style_t * out);

__IPGUI_API__ void ipgui_widget_style_apply_text_shadow(
    const ipgui_widget_t * widget, ipgui_widget_slot_t slot,
    ipgui_text_shadow_style_t * out);

/* ---------------- 全局主题 ---------------- */

/* 切换全局主题；指针变化时自动把主屏幕整屏置脏 */
__IPGUI_API__ void ipgui_widget_style_set_theme(
    const ipgui_widget_style_theme_t * theme);

__IPGUI_API__ const ipgui_widget_style_theme_t * ipgui_widget_style_get_theme(void);

#ifdef __cplusplus
}
#endif

#endif
