#ifndef IPGUI_BLEND_MODE_H
#define IPGUI_BLEND_MODE_H

typedef enum {
    IPGUI_BLEND_NORMAL,
    IPGUI_BLEND_DODGE, /* 颜色减淡 */

    IPGUI_BLEND_ADDITION, /* 颜色加法 */
    IPGUI_BLEND_SUBTRACT, /* 颜色减法 */

    IPGUI_BLEND_MAX,
}ipgui_blend_mode_t;

#endif 