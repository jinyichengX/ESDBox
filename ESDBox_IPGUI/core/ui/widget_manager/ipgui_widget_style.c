// #include "ipgui_widget_style.h"
// #include "ipgui_widget.h"

// /* ANY 槽位的唯一 tag，地址即令牌 */
// const u8_t ipgui_widget_style_slot_any_tag = 0;

// /* ---------------- 标脏 ---------------- */

// static void widget_style_dirty_tree(ipgui_widget_t * widget)
// {
//     struct widget_link_t * root_link;
//     struct widget_link_t * link;

//     if (!widget)
//         return;

//     ipgui_widget_mark_dirty(widget);
//     root_link = &widget->link;
//     link = root_link->first_child;
//     if (!link)
//         return;

//     /* 迭代 DFS，避免深控件树递归爆栈 */
//     while (link) {
//         ipgui_widget_t * cur = ipgui_container_of(link, ipgui_widget_t, link);
//         ipgui_widget_mark_dirty(cur);

//         if (link->first_child) {
//             link = link->first_child;
//             continue;
//         }

//         while (link != root_link) {
//             struct widget_link_t * parent = link->parent;
//             if (!parent) {
//                 link = (struct widget_link_t *)0;
//                 break;
//             }
//             /* 环形兄弟链表尾节点的 sib_next 指回 first_child；同时兼容 NULL 结尾 */
//             if (link->sib_next && link->sib_next != parent->first_child) {
//                 link = link->sib_next;
//                 break;
//             }
//             link = parent;
//         }
//         if (link == root_link)
//             break;
//     }
// }

// /* ---------------- 控件样式设置 ---------------- */

// __IPGUI_API__ void ipgui_widget_style_rule_init(
//     ipgui_widget_style_rule_t * rule,
//     ipgui_widget_slot_t         slot,
//     ipgui_widget_state_t        state_mask,
//     const ipgui_style_t        * style)
// {
//     if (!rule)
//         return;

//     rule->slot       = slot;
//     rule->state_mask = state_mask;
//     rule->style      = style;
//     rule->next       = (ipgui_widget_style_rule_t *)0;
//     rule->owner      = (const ipgui_widget_t *)0;
// }

// __IPGUI_API__ void ipgui_widget_style_set(
//     ipgui_widget_t      * widget,
//     const ipgui_style_t * style)
// {
//     if (!widget || widget->style == style)
//         return;

//     widget->style = style;
//     widget_style_dirty_tree(widget);
// }

// static s32_t widget_has_rule(const ipgui_widget_t * widget,
//                              const ipgui_widget_style_rule_t * rule)
// {
//     const ipgui_widget_style_rule_t * cur;

//     for (cur = widget->style_rules_head; cur; cur = cur->next) {
//         if (cur == rule)
//             return 1;
//     }
//     return 0;
// }

// __IPGUI_API__ s32_t ipgui_widget_style_add(
//     ipgui_widget_t            * widget,
//     ipgui_widget_style_rule_t * rule)
// {
//     if (!widget || !rule || !rule->style)
//         return 0;

//     /* 一个规则节点同一时刻只属于一个控件，重复或跨控件添加直接拒绝 */
//     if (rule->owner || rule->next || widget_has_rule(widget, rule))
//         return 0;

//     rule->next = widget->style_rules_head;
//     widget->style_rules_head = rule;
//     rule->owner = widget;
//     widget_style_dirty_tree(widget);
//     return 1;
// }

// __IPGUI_API__ s32_t ipgui_widget_style_remove_rule(
//     ipgui_widget_t            * widget,
//     ipgui_widget_style_rule_t * rule)
// {
//     ipgui_widget_style_rule_t ** link;

//     if (!widget || !rule)
//         return 0;

//     link = &widget->style_rules_head;

//     while (*link) {
//         if (*link == rule) {
//             *link = rule->next;
//             rule->next  = (ipgui_widget_style_rule_t *)0;
//             rule->owner = (const ipgui_widget_t *)0;
//             widget_style_dirty_tree(widget);
//             return 1;
//         }
//         link = &(*link)->next;
//     }

//     return 0;
// }

// /* 只解除链表关系，不标脏，供 clear/reset 复用 */
// static s32_t widget_style_detach_rules(ipgui_widget_t * widget)
// {
//     ipgui_widget_style_rule_t * rule;
//     ipgui_widget_style_rule_t * next;

//     if (!widget->style_rules_head)
//         return 0;

//     for (rule = widget->style_rules_head; rule; rule = next) {
//         next = rule->next;
//         rule->next = (ipgui_widget_style_rule_t *)0;
//         rule->owner = (const ipgui_widget_t *)0;
//     }

//     widget->style_rules_head = (ipgui_widget_style_rule_t *)0;
//     return 1;
// }

// __IPGUI_API__ void ipgui_widget_style_clear_rules(
//     ipgui_widget_t * widget)
// {
//     if (!widget)
//         return;

//     if (widget_style_detach_rules(widget))
//         widget_style_dirty_tree(widget);
// }

// __IPGUI_API__ void ipgui_widget_style_reset(
//     ipgui_widget_t * widget)
// {
//     if (!widget)
//         return;

//     s32_t changed = widget_style_detach_rules(widget);

//     if (widget->style) {
//         widget->style = (const ipgui_style_t *)0;
//         changed = 1;
//     }
//     if (widget->style_state != IPGUI_WIDGET_STATE_NORMAL) {
//         widget->style_state = IPGUI_WIDGET_STATE_NORMAL;
//         changed = 1;
//     }
//     if (changed)
//         widget_style_dirty_tree(widget);
// }

// __IPGUI_API__ void ipgui_widget_style_set_state(
//     ipgui_widget_t      * widget,
//     ipgui_widget_state_t  state)
// {
//     if (!widget || widget->style_state == state)
//         return;

//     widget->style_state = state;
//     widget_style_dirty_tree(widget);
// }

// __IPGUI_API__ void ipgui_widget_style_add_state(
//     ipgui_widget_t      * widget,
//     ipgui_widget_state_t  state)
// {
//     if (!widget)
//         return;

//     ipgui_widget_style_set_state(
//         widget, (ipgui_widget_state_t)(widget->style_state | state));
// }

// __IPGUI_API__ void ipgui_widget_style_remove_state(
//     ipgui_widget_t      * widget,
//     ipgui_widget_state_t  state)
// {
//     if (!widget)
//         return;

//     ipgui_widget_style_set_state(
//         widget, (ipgui_widget_state_t)(widget->style_state & ~state));
// }

// /* ---------------- 渲染期临时样式 ---------------- */

// /* 嵌套调用安全：saved_style 逐层恢复 */
// __IPGUI_API__ void ipgui_widget_style_scope_begin(
//     ipgui_widget_style_scope_t * scope,
//     ipgui_widget_t             * widget,
//     const ipgui_style_t        * style)
// {
//     if (!scope)
//         return;

//     scope->widget = widget;
//     scope->saved_style = widget ? widget->style : (const ipgui_style_t *)0;

//     if (widget)
//         widget->style = style;
// }

// __IPGUI_API__ void ipgui_widget_style_scope_end(
//     ipgui_widget_style_scope_t * scope)
// {
//     if (!scope)
//         return;

//     if (scope->widget)
//         scope->widget->style = scope->saved_style;

//     scope->widget = (ipgui_widget_t *)0;
//     scope->saved_style = (const ipgui_style_t *)0;
// }

// /* ---------------- 规则匹配 ---------------- */

// static s32_t state_mask_popcount(ipgui_widget_state_t mask)
// {
//     s32_t n = 0;

//     while (mask) {
//         n += (mask & 1u);
//         mask >>= 1;
//     }
//     return n;
// }

// /* DISABLED > PRESSED > FOCUSED > CHECKED > SELECTED */
// static const ipgui_widget_state_t s_state_priority[] = {
//     IPGUI_WIDGET_STATE_DISABLED,
//     IPGUI_WIDGET_STATE_PRESSED,
//     IPGUI_WIDGET_STATE_FOCUSED,
//     IPGUI_WIDGET_STATE_CHECKED,
//     IPGUI_WIDGET_STATE_SELECTED,
// };

// static s32_t state_mask_priority(ipgui_widget_state_t mask)
// {
//     s32_t i;
//     s32_t n = (s32_t)(sizeof(s_state_priority) / sizeof(s_state_priority[0]));

//     for (i = 0; i < n; i++) {
//         if (mask & s_state_priority[i])
//             return n - i;
//     }
//     return 0;
// }

// /* 命中优先级：状态位数多 > 固定状态优先级 > 精确槽位 > 链表顺序（后添加优先） */
// static s32_t rule_better(s32_t cand_bits,
//                          s32_t cand_prio,
//                          s32_t cand_exact,
//                          s32_t best_bits,
//                          s32_t best_prio,
//                          s32_t best_exact)
// {
//     if (cand_bits != best_bits)
//         return cand_bits > best_bits;
//     if (cand_prio != best_prio)
//         return cand_prio > best_prio;
//     return cand_exact > best_exact;
// }

// /* 一次遍历同时选出状态规则与基础规则的最优样式 */
// static void find_rule_styles(const ipgui_widget_t * widget,
//                              ipgui_widget_slot_t    slot,
//                              ipgui_widget_state_t   state,
//                              const ipgui_style_t ** state_style,
//                              const ipgui_style_t ** base_style)
// {
//     const ipgui_widget_style_rule_t * rule;
//     s32_t sb = -1, sp = -1, se = -1; /* 状态规则 best bits/prio/exact */
//     s32_t bb = -1, bp = -1, be = -1; /* 基础规则 best bits/prio/exact */

//     *state_style = (const ipgui_style_t *)0;
//     *base_style  = (const ipgui_style_t *)0;

//     if (!widget)
//         return;

//     for (rule = widget->style_rules_head; rule; rule = rule->next) {
//         s32_t exact;

//         if (!rule->style)
//             continue;

//         if (slot != IPGUI_WIDGET_SLOT_ANY &&
//             rule->slot != slot && rule->slot != IPGUI_WIDGET_SLOT_ANY)
//             continue;

//         /* state_mask 中的状态位必须全部处于当前 state 中 */
//         if ((state & rule->state_mask) != rule->state_mask)
//             continue;

//         exact = (rule->slot == slot) ? 1 : 0;

//         if (rule->state_mask != 0) {
//             s32_t bits = state_mask_popcount(rule->state_mask);
//             s32_t prio = state_mask_priority(rule->state_mask);
//             if (rule_better(bits, prio, exact, sb, sp, se)) {
//                 *state_style = rule->style;
//                 sb = bits; sp = prio; se = exact;
//             }
//         } else {
//             if (rule_better(0, 0, exact, bb, bp, be)) {
//                 *base_style = rule->style;
//                 bb = 0; bp = 0; be = exact;
//             }
//         }
//     }
// }

// /* 父链直接走控件树 link.parent；树根哨兵和游离态返回 NULL */
// static const ipgui_widget_t * widget_parent_const(
//     const ipgui_widget_t * widget)
// {
//     struct widget_link_t * parent_link;

//     if (!widget)
//         return (const ipgui_widget_t *)0;

//     parent_link = widget->link.parent;
//     if (!parent_link || parent_link == &widget->link)
//         return (const ipgui_widget_t *)0;

//     if (IPGUI_YES == ipgui_widget_link_is_root(parent_link))
//         return (const ipgui_widget_t *)0;

//     return (const ipgui_widget_t *)
//         ((const u8_t *)parent_link - ipgui_offsetof(ipgui_widget_t, link));
// }

// /* ---------------- 属性解析 ---------------- */

// /* 显式继承白名单查表（O(1)），避免依赖枚举排列顺序 */
// static const u8_t s_inheritable_prop_map[IPGUI_STYLE_PROP_MAX] = {
//     [IPGUI_TEXT_FONT]              = 1,
//     [IPGUI_TEXT_PAINT_TYPE]        = 1,
//     [IPGUI_TEXT_OPACITY]           = 1,
//     [IPGUI_TEXT_LINE_SPACING]      = 1,
//     [IPGUI_TEXT_BLEND_MODE]        = 1,
//     [IPGUI_TEXT_COLOR]             = 1,
//     [IPGUI_TEXT_GRAD_COLOR]        = 1,
//     [IPGUI_TEXT_IMAGE]             = 1,
//     [IPGUI_TEXT_SHADOW_COLOR]      = 1,
//     [IPGUI_TEXT_SHADOW_OPACITY]    = 1,
//     [IPGUI_TEXT_SHADOW_BLUR]       = 1,
//     [IPGUI_TEXT_SHADOW_OFFSET_X]   = 1,
//     [IPGUI_TEXT_SHADOW_OFFSET_Y]   = 1,
//     [IPGUI_TEXT_SHADOW_QUALITY]    = 1,
//     [IPGUI_TEXT_SHADOW_BLEND_MODE] = 1,
// };

// static s32_t widget_style_prop_inheritable(ipgui_style_prop_t prop)
// {
//     if ((s32_t)prop < 0 || prop >= IPGUI_STYLE_PROP_MAX)
//         return 0;
//     return s_inheritable_prop_map[prop];
// }

// /* 单控件显式值解析：状态规则 → 基础规则（mask=0，按槽位）→ 默认样式 */
// static s32_t widget_get_explicit_prop(const ipgui_widget_t * widget,
//                                       const ipgui_style_t  * state_style,
//                                       const ipgui_style_t  * base_style,
//                                       ipgui_style_prop_t     prop,
//                                       ipgui_style_val_t    * out)
// {
//     if (state_style && ipgui_style_get(state_style, prop, out))
//         return 1;

//     if (base_style && ipgui_style_get(base_style, prop, out))
//         return 1;

//     if (widget && widget->style && ipgui_style_get(widget->style, prop, out))
//         return 1;

//     return 0;
// }

// static s32_t widget_get_prop(const ipgui_widget_t * widget,
//                              ipgui_widget_slot_t    slot,
//                              ipgui_style_prop_t     prop,
//                              ipgui_style_val_t    * out)
// {
//     const ipgui_style_t * state_style;
//     const ipgui_style_t * base_style;

//     if (!widget)
//         return 0;

//     find_rule_styles(widget, slot, widget->style_state,
//                      &state_style, &base_style);

//     return widget_get_explicit_prop(widget, state_style, base_style,
//                                     prop, out);
// }

// /* 父链继承查询（仅白名单属性） */
// static s32_t widget_inherit_prop(const ipgui_widget_t * widget,
//                                  ipgui_widget_slot_t    slot,
//                                  ipgui_style_prop_t     prop,
//                                  ipgui_style_val_t    * out)
// {
//     const ipgui_widget_t * cur_widget;

//     if (!widget || !widget_style_prop_inheritable(prop))
//         return 0;

//     cur_widget = widget_parent_const(widget);
//     while (cur_widget) {
//         if (widget_get_prop(cur_widget, slot, prop, out) ||
//             (slot != IPGUI_WIDGET_SLOT_ANY &&
//              widget_get_prop(cur_widget, IPGUI_WIDGET_SLOT_ANY, prop, out)))
//             return 1;
//         cur_widget = widget_parent_const(cur_widget);
//     }

//     return 0;
// }

// __IPGUI_API__ s32_t ipgui_widget_style_get_prop(
//     const ipgui_widget_t * widget,
//     ipgui_widget_slot_t    slot,
//     ipgui_style_prop_t     prop,
//     ipgui_style_val_t    * out)
// {
//     ipgui_style_val_t v = {0};

//     if ((s32_t)prop < 0 || prop >= IPGUI_STYLE_PROP_MAX) {
//         if (out)
//             *out = v;
//         return 0;
//     }

//     if (widget_get_prop(widget, slot, prop, &v) ||
//         widget_inherit_prop(widget, slot, prop, &v)) {
//         if (out) *out = v;
//         return 1;
//     }

//     ipgui_style_prop_default(prop, &v);
//     if (out)
//         *out = v;
//     return 0;
// }

// /* ---------------- 生成绘制参数 ----------------
//  *
//  * 把生效属性收进临时 ipgui_style_t，再交给 ipgui_style_apply_* 处理。
//  */

// #define WIDGET_STYLE_ITEMS_MAX 10

// typedef struct {
//     const ipgui_style_prop_t * props;
//     u8_t                       count;
// } prop_group_t;

// #define PROP_GROUP(arr) \
//     { (arr), (u8_t)(sizeof(arr) / sizeof((arr)[0])) }

// #define IS_GROUP_SIZE_OK(arr_) \
//     (sizeof(arr_) / sizeof((arr_)[0]) <= WIDGET_STYLE_ITEMS_MAX)

// static const ipgui_style_prop_t s_box_shape_props[] = {
//     IPGUI_BOX_LEFT_PADDING, IPGUI_BOX_RIGHT_PADDING,
//     IPGUI_BOX_TOP_PADDING, IPGUI_BOX_BOTTOM_PADDING,
//     IPGUI_BOX_LEFT_TOP_RADIUS, IPGUI_BOX_LEFT_BOTTOM_RADIUS,
//     IPGUI_BOX_RIGHT_TOP_RADIUS, IPGUI_BOX_RIGHT_BOTTOM_RADIUS,
// };

// static const ipgui_style_prop_t s_box_bg_props[] = {
//     IPGUI_BOX_BG_PAINT_TYPE, IPGUI_BOX_BG_OPACITY, IPGUI_BOX_BG_BLEND_MODE,
//     IPGUI_BOX_BG_COLOR, IPGUI_BOX_BG_GRAD_COLOR, IPGUI_BOX_BG_IMAGE,
// };

// static const ipgui_style_prop_t s_box_border_props[] = {
//     IPGUI_BOX_BORDER_PAINT_TYPE, IPGUI_BOX_BORDER_OPACITY,
//     IPGUI_BOX_BORDER_BLEND_MODE, IPGUI_BOX_BORDER_COLOR,
//     IPGUI_BOX_BORDER_GRAD_COLOR, IPGUI_BOX_BORDER_IMAGE,
//     IPGUI_BOX_BORDER_WIDTH,
// };

// static const ipgui_style_prop_t s_box_shadow_props[] = {
//     IPGUI_BOX_SHADOW_PAINT_TYPE, IPGUI_BOX_SHADOW_OPACITY,
//     IPGUI_BOX_SHADOW_BLEND_MODE, IPGUI_BOX_SHADOW_BLUR,
//     IPGUI_BOX_SHADOW_SPREAD, IPGUI_BOX_SHADOW_OFFSET_X,
//     IPGUI_BOX_SHADOW_OFFSET_Y, IPGUI_BOX_SHADOW_COLOR,
//     IPGUI_BOX_SHADOW_GRAD_COLOR, IPGUI_BOX_SHADOW_IMAGE,
// };

// static const ipgui_style_prop_t s_arc_props[] = {
//     IPGUI_ARC_PAINT_TYPE, IPGUI_ARC_OPACITY, IPGUI_ARC_BLEND_MODE,
//     IPGUI_ARC_COLOR, IPGUI_ARC_GRAD_COLOR, IPGUI_ARC_IMAGE,
//     IPGUI_ARC_SEP_TYPE, IPGUI_ARC_EEP_STYLE,
// };

// static const ipgui_style_prop_t s_line_props[] = {
//     IPGUI_LINE_PAINT_TYPE, IPGUI_LINE_OPACITY, IPGUI_LINE_BLEND_MODE,
//     IPGUI_LINE_COLOR, IPGUI_LINE_GRAD_COLOR, IPGUI_LINE_IMAGE,
//     IPGUI_LINE_CAP, IPGUI_LINE_WIDTH,
// };

// static const ipgui_style_prop_t s_triangle_props[] = {
//     IPGUI_TRIANGLE_PAINT_TYPE, IPGUI_TRIANGLE_OPACITY,
//     IPGUI_TRIANGLE_BLEND_MODE, IPGUI_TRIANGLE_COLOR,
//     IPGUI_TRIANGLE_GRAD_COLOR, IPGUI_TRIANGLE_IMAGE,
// };

// static const ipgui_style_prop_t s_image_props[] = {
//     IPGUI_IMAGE_OPACITY, IPGUI_IMAGE_BLEND_MODE,
// };

// static const ipgui_style_prop_t s_icon_props[] = {
//     IPGUI_ICON_PAINT_TYPE, IPGUI_ICON_OPACITY, IPGUI_ICON_BLEND_MODE,
//     IPGUI_ICON_COLOR, IPGUI_ICON_GRAD_COLOR, IPGUI_ICON_IMAGE,
// };

// static const ipgui_style_prop_t s_filled_circle_props[] = {
//     IPGUI_FILLED_CIRCLE_PAINT_TYPE, IPGUI_FILLED_CIRCLE_OPACITY,
//     IPGUI_FILLED_CIRCLE_BLEND_MODE, IPGUI_FILLED_CIRCLE_COLOR,
//     IPGUI_FILLED_CIRCLE_GRAD_COLOR, IPGUI_FILLED_CIRCLE_IMAGE,
// };

// static const ipgui_style_prop_t s_text_props[] = {
//     IPGUI_TEXT_FONT, IPGUI_TEXT_PAINT_TYPE, IPGUI_TEXT_OPACITY,
//     IPGUI_TEXT_LINE_SPACING, IPGUI_TEXT_BLEND_MODE, IPGUI_TEXT_COLOR,
//     IPGUI_TEXT_GRAD_COLOR, IPGUI_TEXT_IMAGE,
// };

// static const ipgui_style_prop_t s_text_shadow_props[] = {
//     IPGUI_TEXT_SHADOW_COLOR, IPGUI_TEXT_SHADOW_OPACITY,
//     IPGUI_TEXT_SHADOW_BLUR, IPGUI_TEXT_SHADOW_OFFSET_X,
//     IPGUI_TEXT_SHADOW_OFFSET_Y, IPGUI_TEXT_SHADOW_QUALITY,
//     IPGUI_TEXT_SHADOW_BLEND_MODE,
// };

// typedef char prop_group_fits_box_shape[
//     IS_GROUP_SIZE_OK(s_box_shape_props) ? 1 : -1];
// typedef char prop_group_fits_box_bg[
//     IS_GROUP_SIZE_OK(s_box_bg_props) ? 1 : -1];
// typedef char prop_group_fits_box_border[
//     IS_GROUP_SIZE_OK(s_box_border_props) ? 1 : -1];
// typedef char prop_group_fits_box_shadow[
//     IS_GROUP_SIZE_OK(s_box_shadow_props) ? 1 : -1];
// typedef char prop_group_fits_arc[
//     IS_GROUP_SIZE_OK(s_arc_props) ? 1 : -1];
// typedef char prop_group_fits_line[
//     IS_GROUP_SIZE_OK(s_line_props) ? 1 : -1];
// typedef char prop_group_fits_triangle[
//     IS_GROUP_SIZE_OK(s_triangle_props) ? 1 : -1];
// typedef char prop_group_fits_image[
//     IS_GROUP_SIZE_OK(s_image_props) ? 1 : -1];
// typedef char prop_group_fits_icon[
//     IS_GROUP_SIZE_OK(s_icon_props) ? 1 : -1];
// typedef char prop_group_fits_filled_circle[
//     IS_GROUP_SIZE_OK(s_filled_circle_props) ? 1 : -1];
// typedef char prop_group_fits_text[
//     IS_GROUP_SIZE_OK(s_text_props) ? 1 : -1];
// typedef char prop_group_fits_text_shadow[
//     IS_GROUP_SIZE_OK(s_text_shadow_props) ? 1 : -1];

// static const prop_group_t s_box_shape_group = PROP_GROUP(s_box_shape_props);
// static const prop_group_t s_box_bg_group = PROP_GROUP(s_box_bg_props);
// static const prop_group_t s_box_border_group = PROP_GROUP(s_box_border_props);
// static const prop_group_t s_box_shadow_group = PROP_GROUP(s_box_shadow_props);
// static const prop_group_t s_arc_group = PROP_GROUP(s_arc_props);
// static const prop_group_t s_line_group = PROP_GROUP(s_line_props);
// static const prop_group_t s_triangle_group = PROP_GROUP(s_triangle_props);
// static const prop_group_t s_image_group = PROP_GROUP(s_image_props);
// static const prop_group_t s_icon_group = PROP_GROUP(s_icon_props);
// static const prop_group_t s_filled_circle_group = PROP_GROUP(s_filled_circle_props);
// static const prop_group_t s_text_group = PROP_GROUP(s_text_props);
// static const prop_group_t s_text_shadow_group = PROP_GROUP(s_text_shadow_props);

// static void resolve_group(const ipgui_widget_t * widget,
//                           ipgui_widget_slot_t    slot,
//                           const prop_group_t   * group,
//                           ipgui_style_item_t   * items,
//                           ipgui_style_t        * out)
// {
//     const ipgui_style_t * state_style = (const ipgui_style_t *)0;
//     const ipgui_style_t * base_style  = (const ipgui_style_t *)0;
//     u32_t i;
//     u32_t n = 0;

//     if (widget) {
//         find_rule_styles(widget, slot, widget->style_state,
//                          &state_style, &base_style);
//     }

//     for (i = 0; i < group->count; i++) {
//         ipgui_style_prop_t prop = group->props[i];
//         ipgui_style_val_t  v;

//         if (widget_get_explicit_prop(widget, state_style, base_style,
//                                      prop, &v) ||
//             widget_inherit_prop(widget, slot, prop, &v)) {
//             items[n].props = prop;
//             items[n].vals  = v;
//             n++;
//         }
//     }

//     ipgui_style_init(out, items, WIDGET_STYLE_ITEMS_MAX);
//     out->count = n;
// }

// __IPGUI_API__ void ipgui_widget_style_apply_box_shape(
//     const ipgui_widget_t * widget, ipgui_widget_slot_t slot,
//     ipgui_box_style_t * out)
// {
//     ipgui_style_item_t items[WIDGET_STYLE_ITEMS_MAX];
//     ipgui_style_t      resolved;

//     if (!out) return;
//     resolve_group(widget, slot, &s_box_shape_group, items, &resolved);
//     ipgui_style_apply_box_shape(&resolved, out);
// }

// __IPGUI_API__ void ipgui_widget_style_apply_box_bg(
//     const ipgui_widget_t * widget, ipgui_widget_slot_t slot,
//     ipgui_box_bg_style_t * out)
// {
//     ipgui_style_item_t items[WIDGET_STYLE_ITEMS_MAX];
//     ipgui_style_t      resolved;

//     if (!out) return;
//     resolve_group(widget, slot, &s_box_bg_group, items, &resolved);
//     ipgui_style_apply_box_bg(&resolved, out);
// }

// __IPGUI_API__ void ipgui_widget_style_apply_box_border(
//     const ipgui_widget_t * widget, ipgui_widget_slot_t slot,
//     ipgui_box_border_style_t * out)
// {
//     ipgui_style_item_t items[WIDGET_STYLE_ITEMS_MAX];
//     ipgui_style_t      resolved;

//     if (!out) return;
//     resolve_group(widget, slot, &s_box_border_group, items, &resolved);
//     ipgui_style_apply_box_border(&resolved, out);
// }

// __IPGUI_API__ void ipgui_widget_style_apply_box_shadow(
//     const ipgui_widget_t * widget, ipgui_widget_slot_t slot,
//     ipgui_box_outer_shadow_style_t * out)
// {
//     ipgui_style_item_t items[WIDGET_STYLE_ITEMS_MAX];
//     ipgui_style_t      resolved;

//     if (!out) return;
//     resolve_group(widget, slot, &s_box_shadow_group, items, &resolved);
//     ipgui_style_apply_box_shadow(&resolved, out);
// }

// __IPGUI_API__ void ipgui_widget_style_apply_arc(
//     const ipgui_widget_t * widget, ipgui_widget_slot_t slot,
//     ipgui_arc_style_t * out)
// {
//     ipgui_style_item_t items[WIDGET_STYLE_ITEMS_MAX];
//     ipgui_style_t      resolved;

//     if (!out) return;
//     resolve_group(widget, slot, &s_arc_group, items, &resolved);
//     ipgui_style_apply_arc(&resolved, out);
// }

// __IPGUI_API__ void ipgui_widget_style_apply_line(
//     const ipgui_widget_t * widget, ipgui_widget_slot_t slot,
//     ipgui_line_style_t * out)
// {
//     ipgui_style_item_t items[WIDGET_STYLE_ITEMS_MAX];
//     ipgui_style_t      resolved;

//     if (!out) return;
//     resolve_group(widget, slot, &s_line_group, items, &resolved);
//     ipgui_style_apply_line(&resolved, out);
// }

// __IPGUI_API__ void ipgui_widget_style_apply_triangle(
//     const ipgui_widget_t * widget, ipgui_widget_slot_t slot,
//     ipgui_triangle_style_t * out)
// {
//     ipgui_style_item_t items[WIDGET_STYLE_ITEMS_MAX];
//     ipgui_style_t      resolved;

//     if (!out) return;
//     resolve_group(widget, slot, &s_triangle_group, items, &resolved);
//     ipgui_style_apply_triangle(&resolved, out);
// }

// __IPGUI_API__ void ipgui_widget_style_apply_image(
//     const ipgui_widget_t * widget, ipgui_widget_slot_t slot,
//     ipgui_image_draw_style_t * out)
// {
//     ipgui_style_item_t items[WIDGET_STYLE_ITEMS_MAX];
//     ipgui_style_t      resolved;

//     if (!out) return;
//     resolve_group(widget, slot, &s_image_group, items, &resolved);
//     ipgui_style_apply_image(&resolved, out);
// }

// __IPGUI_API__ void ipgui_widget_style_apply_icon(
//     const ipgui_widget_t * widget, ipgui_widget_slot_t slot,
//     ipgui_draw_icon_style_t * out)
// {
//     ipgui_style_item_t items[WIDGET_STYLE_ITEMS_MAX];
//     ipgui_style_t      resolved;

//     if (!out) return;
//     resolve_group(widget, slot, &s_icon_group, items, &resolved);
//     ipgui_style_apply_icon(&resolved, out);
// }

// __IPGUI_API__ void ipgui_widget_style_apply_filled_circle(
//     const ipgui_widget_t * widget, ipgui_widget_slot_t slot,
//     ipgui_filled_circle_style_t * out)
// {
//     ipgui_style_item_t items[WIDGET_STYLE_ITEMS_MAX];
//     ipgui_style_t      resolved;

//     if (!out) return;
//     resolve_group(widget, slot, &s_filled_circle_group, items, &resolved);
//     ipgui_style_apply_filled_circle(&resolved, out);
// }

// __IPGUI_API__ void ipgui_widget_style_apply_text(
//     const ipgui_widget_t * widget, ipgui_widget_slot_t slot,
//     ipgui_font_style_t * out)
// {
//     ipgui_style_item_t items[WIDGET_STYLE_ITEMS_MAX];
//     ipgui_style_t      resolved;

//     if (!out) return;
//     resolve_group(widget, slot, &s_text_group, items, &resolved);
//     ipgui_style_apply_text(&resolved, out);
// }

// __IPGUI_API__ void ipgui_widget_style_apply_text_shadow(
//     const ipgui_widget_t * widget, ipgui_widget_slot_t slot,
//     ipgui_text_shadow_style_t * out)
// {
//     ipgui_style_item_t items[WIDGET_STYLE_ITEMS_MAX];
//     ipgui_style_t      resolved;

//     if (!out) return;
//     resolve_group(widget, slot, &s_text_shadow_group, items, &resolved);
//     ipgui_style_apply_text_shadow(&resolved, out);
// }

// #undef PROP_GROUP
