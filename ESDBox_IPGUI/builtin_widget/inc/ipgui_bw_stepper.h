#ifndef IPGUI_BW_STEPPER_H
#define IPGUI_BW_STEPPER_H

/*
 * 数字步进器
 *
 * - 胶囊底 + 左右圆形 -/+ 按钮，中间显示当前数值
 * - 点击按钮按 step 增减，到达 min / max 时对应按钮变灰
 * - 按钮尺寸、字号随控件高度自适应
 */

#ifdef __cplusplus
extern "C" {
#endif

#include "ipgui_widget.h"
#include "ipgui_color.h"

/* 建议高度 36 ~ 48，宽度至少 120 */
ipgui_widget_t * ipgui_bw_stepper_create(
    ipgui_widget_t * parent,
    ipgui_coord_t x, ipgui_coord_t y,
    ipgui_coord_t w, ipgui_coord_t h,
    s32_t value, s32_t min, s32_t max, s32_t step);

void ipgui_bw_stepper_set_value(ipgui_widget_t * widget, s32_t value);
s32_t ipgui_bw_stepper_get_value(ipgui_widget_t * widget);

#ifdef __cplusplus
}
#endif

#endif /* IPGUI_BW_STEPPER_H */
