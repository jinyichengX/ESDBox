#include "ipgui_bw_stepper.h"
#include "ipgui_bw_theme.h"
#include "ipgui_memory.h"

#define BW_STP_PAD  1

typedef struct {
    s32_t   value;
    s32_t   min;
    s32_t   max;
    s32_t   step;
    u8_t    pressed;    /* 0 = 未按下，1 = 减号，2 = 加号 */
} ipgui_bw_stepper_t;

typedef struct {
    ipgui_aabb_t  box;
    ipgui_coord_t visual_h;
    ipgui_coord_t cy;
    ipgui_coord_t btn_r;
    ipgui_coord_t minus_cx;
    ipgui_coord_t plus_cx;
} bw_stp_geom_t;

static u8_t bw_stp_geom(
    ipgui_widget_t * widget, bw_stp_geom_t * g)
{
    ipgui_coord_t inset, max_r;

    g->box.start.x = BW_STP_PAD;
    g->box.start.y = BW_STP_PAD;
    g->box.end.x   = widget->w - 1 - BW_STP_PAD;
    g->box.end.y   = widget->h - 1 - BW_STP_PAD;

    g->visual_h = ipgui_aabb_height(&g->box);
    if (g->visual_h < 16 || ipgui_aabb_width(&g->box) < 60)
        return 0;

    inset = (g->visual_h >= 28) ? 3 : 2;

    /* 圆钮直径先按高度取，再按可用宽度收窄，避免窄控件上左右重叠 */
    g->btn_r = (g->visual_h - inset * 2) / 2;
    max_r    = (ipgui_aabb_width(&g->box) - inset * 2 - 8) / 4;
    if (g->btn_r > max_r) g->btn_r = max_r;
    if (g->btn_r < 4) return 0;

    g->cy       = (g->box.start.y + g->box.end.y) / 2;
    g->minus_cx = g->box.start.x + inset + g->btn_r;
    g->plus_cx  = g->box.end.x   - inset - g->btn_r;

    return 1;
}

static void bw_stp_format(s32_t value, char * buf)
{
    char    tmp[12];
    u32_t   u, n = 0, i = 0;
    u8_t    neg = 0;

    if (value < 0) {
        neg = 1;
        u   = (u32_t)(-value);
    } else {
        u = (u32_t)value;
    }

    do {
        tmp[n ++] = (char)('0' + u % 10u);
        u /= 10u;
    } while (u && n < 11);

    if (neg) buf[i ++] = '-';
    while (n > 0) buf[i ++] = tmp[-- n];
    buf[i] = '\0';
}

static void bw_stp_draw_button(
    ipgui_surf_t * s, ipgui_coord_t cx, ipgui_coord_t cy,
    ipgui_coord_t r, u8_t hot, u8_t disabled, const char * sign)
{
    ipgui_aabb_t        box;
    ipgui_color_t       top, bot, border, text;
    const ipgui_font_t * font;

    box.start.x = cx - r;
    box.start.y = cy - r;
    box.end.x   = cx + r;
    box.end.y   = cy + r;

    if (disabled) {
        top    = BW_DISABLED_BG;
        bot    = BW_DISABLED_BG;
        border = ipgui_bw_mix(BW_BORDER, BW_SURFACE_TOP, 40);
        text   = BW_DISABLED_TEXT;
    } else if (hot) {
        top    = BW_ACCENT_SOFT;
        bot    = BW_ACCENT_SOFT;
        border = ipgui_bw_mix(BW_BORDER, BW_ACCENT_TOP, 45);
        text   = BW_ACCENT_DEEP;
    } else {
        top    = ipgui_bw_color(0xF3, 0xF6, 0xFC, 0xFF);
        bot    = ipgui_bw_color(0xEC, 0xF0, 0xF9, 0xFF);
        border = BW_BORDER;
        text   = BW_ACCENT_DEEP;
    }

    ipgui_bw_fill_vgrad(s, &box, r, top, bot, 255);
    ipgui_bw_stroke_box(s, &box, r, 1, border, 220);

    font = ipgui_bw_font_for_height(IPGUI_MIN(r * 2, 28));
    ipgui_bw_text_center(s, &box, font, sign, text, 255);
}

static void bw_stp_render(
    ipgui_widget_t * widget, ipgui_widget_render_ctx_t * ctx)
{
    ipgui_bw_stepper_t * st = (ipgui_bw_stepper_t *)widget->priv_data;
    ipgui_surf_t       * s  = ctx->surf;
    bw_stp_geom_t        g;
    ipgui_coord_t        radius;
    ipgui_aabb_t         tb;
    ipgui_color_t        text_color;
    const ipgui_font_t * font;
    char                 buf[16];
    u8_t                 minus_off, plus_off;

    if (!st || !s) return;
    if (!bw_stp_geom(widget, &g)) return;

    radius = g.visual_h / 2;
    if (radius > 16) radius = 16;
    if (radius < 4)  radius = 4;

    /* ---------------- 胶囊底 ---------------- */
    ipgui_bw_fill_vgrad(s, &g.box, radius,
                        BW_SURFACE_TOP, BW_SURFACE_BOT, 255);
    ipgui_bw_stroke_box(s, &g.box, radius, 1, BW_BORDER, 235);

    /* ---------------- 左右圆钮 ---------------- */
    minus_off = (st->value <= st->min) ? 1 : 0;
    plus_off  = (st->value >= st->max) ? 1 : 0;

    bw_stp_draw_button(s, g.minus_cx, g.cy, g.btn_r,
                       (u8_t)(st->pressed == 1), minus_off, "-");
    bw_stp_draw_button(s, g.plus_cx, g.cy, g.btn_r,
                       (u8_t)(st->pressed == 2), plus_off, "+");

    /* ---------------- 中间数值 ---------------- */
    tb.start.x = g.minus_cx + g.btn_r + 4;
    tb.start.y = g.box.start.y;
    tb.end.x   = g.plus_cx - g.btn_r - 4;
    tb.end.y   = g.box.end.y;

    if (tb.end.x < tb.start.x) return;

    font       = ipgui_bw_font_for_height(IPGUI_MIN(g.visual_h, 34));
    text_color = BW_TEXT;

    bw_stp_format(st->value, buf);
    ipgui_bw_text_center(s, &tb, font, buf, text_color, 255);
}

static u8_t bw_stp_side_at(
    ipgui_widget_t * widget, ipgui_coord_t x, ipgui_coord_t y)
{
    bw_stp_geom_t g;
    s32_t         dx, dy, r2;

    if (!bw_stp_geom(widget, &g)) return 0;

    r2 = (s32_t)(g.btn_r + 2) * (s32_t)(g.btn_r + 2);

    dx = (s32_t)x - (s32_t)g.minus_cx;
    dy = (s32_t)y - (s32_t)g.cy;
    if (dx * dx + dy * dy <= r2) return 1;

    dx = (s32_t)x - (s32_t)g.plus_cx;
    dy = (s32_t)y - (s32_t)g.cy;
    if (dx * dx + dy * dy <= r2) return 2;

    return 0;
}

static void bw_stp_apply(ipgui_widget_t * widget, u8_t side)
{
    ipgui_bw_stepper_t * st = (ipgui_bw_stepper_t *)widget->priv_data;
    s32_t                next;

    next = (side == 1) ? (st->value - st->step)
                       : (st->value + st->step);

    if (next < st->min) next = st->min;
    if (next > st->max) next = st->max;

    if (next != st->value) {
        st->value = next;
        ipgui_widget_mark_dirty(widget);
    }
}

static void bw_stp_event(
    ipgui_widget_t * widget, ipgui_widget_evt_t * evt)
{
    ipgui_bw_stepper_t * st = (ipgui_bw_stepper_t *)widget->priv_data;

    if (!st) return;

    switch (evt->type) {
    case IPGUI_WIDGET_EVENT_PRESSED:
        if (!st->pressed) {
            u8_t side = bw_stp_side_at(widget,
                evt->evt.pressed_evt.x, evt->evt.pressed_evt.y);

            if (side) {
                st->pressed = side;
                ipgui_widget_mark_dirty(widget);
            }
        }
        break;

    case IPGUI_WIDGET_EVENT_RELEASED:
        if (st->pressed) {
            u8_t side    = bw_stp_side_at(widget,
                evt->evt.released_evt.x, evt->evt.released_evt.y);
            u8_t pressed = st->pressed;

            st->pressed = 0;
            if (side == pressed)
                bw_stp_apply(widget, side);
            ipgui_widget_mark_dirty(widget);
        }
        break;

    default:
        break;
    }
}

ipgui_widget_t * ipgui_bw_stepper_create(
    ipgui_widget_t * parent,
    ipgui_coord_t x, ipgui_coord_t y,
    ipgui_coord_t w, ipgui_coord_t h,
    s32_t value, s32_t min, s32_t max, s32_t step)
{
    ipgui_widget_t      * widget;
    ipgui_bw_stepper_t  * st;

    widget = ipgui_widget_create(parent);
    if (!widget) return (ipgui_widget_t *)0;

    st = (ipgui_bw_stepper_t *)
        ipgui_mem_alloc_def(sizeof(ipgui_bw_stepper_t));
    if (!st) {
        ipgui_widget_link_detach(&widget->link);
        ipgui_mem_free_def(widget);
        return (ipgui_widget_t *)0;
    }
    ipgui_memset((void *)st, 0, sizeof(ipgui_bw_stepper_t));

    widget->x = x; widget->y = y;
    widget->w = w; widget->h = h;
    widget->priv_data = st;
    widget->render        = bw_stp_render;
    widget->event_handler = bw_stp_event;
    widget->name          = "bw_stepper";

    if (min > max) {
        s32_t t = min;
        min = max;
        max = t;
    }
    if (step < 0) step = -step;
    if (step == 0) step = 1;

    st->min   = min;
    st->max   = max;
    st->step  = step;

    if (value < min) value = min;
    if (value > max) value = max;
    st->value = value;

    return widget;
}

void ipgui_bw_stepper_set_value(ipgui_widget_t * widget, s32_t value)
{
    ipgui_bw_stepper_t * st;

    if (!widget || !widget->priv_data) return;
    st = (ipgui_bw_stepper_t *)widget->priv_data;

    if (value < st->min) value = st->min;
    if (value > st->max) value = st->max;

    st->value = value;
    ipgui_widget_mark_dirty(widget);
}

s32_t ipgui_bw_stepper_get_value(ipgui_widget_t * widget)
{
    ipgui_bw_stepper_t * st;

    if (!widget || !widget->priv_data) return 0;
    st = (ipgui_bw_stepper_t *)widget->priv_data;
    return st->value;
}
