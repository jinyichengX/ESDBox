#include <stdio.h>
#include <string.h>
#include "ipgui_core.h"
#include "ipgui_widget_style.h"
#include "ipgui_widget.h"
#include "ipgui_screen.h"
#include "ipgui_draw_arc.h"
#include "ipgui_draw_filled_circle.h"

#define W 800
#define H 480

IPGUI_WIDGET_SLOT_DEFINE(ring_track);
IPGUI_WIDGET_SLOT_DEFINE(ring_progress);
#define RING_SLOT_TRACK    IPGUI_WIDGET_SLOT_TOKEN(ring_track)
#define RING_SLOT_PROGRESS IPGUI_WIDGET_SLOT_TOKEN(ring_progress)

static u8_t fb[W * H * 4];

ipgui_scr_t main_screen;

void ipgui_widget_mark_dirty(ipgui_widget_t * widget) { (void)widget; }
void ipgui_widget_link_init(struct widget_link_t * link)
{ memset(link, 0, sizeof(*link)); link->parent = link; }
ipgui_yes_no_t ipgui_widget_link_is_root(struct widget_link_t * link)
{ return (link && link->parent) ? IPGUI_NO : IPGUI_YES; }

static ipgui_color_t col(u32_t rgb)
{
    ipgui_color_t c;
    IPGUI_COLOR_SET(c, 255, rgb);
    return c;
}

static void draw_arc_style(ipgui_surf_t * surf,
                           ipgui_coord_t cx, ipgui_coord_t cy,
                           ipgui_coord_t er, ipgui_coord_t ir,
                           ipgui_arc_angle_t start, u16_t angle,
                           const ipgui_widget_t * w,
                           ipgui_widget_slot_t slot)
{
    ipgui_arc_style_t st;
    ipgui_arc_t arc;

    arc.cx = cx; arc.cy = cy;
    arc.er = er; arc.ir = ir;
    arc.start = start;
    arc.dir = IPGUI_ARC_DRAW_DIR_CCW;
    arc.angle = angle;

    ipgui_widget_style_apply_arc(w, slot, &st);
    ipgui_draw_arc(surf, NULL, &arc, &st);
}

int main(void)
{
    static ipgui_style_item_t track_items[8], prog_items[8];
    static ipgui_style_item_t press_items[8], badge_items[8];
    static ipgui_style_t track_style, prog_style, press_style, badge_style;
    ipgui_widget_style_rule_t left_rules[3] = {
        IPGUI_WIDGET_STYLE_RULE(RING_SLOT_TRACK, 0, &track_style),
        IPGUI_WIDGET_STYLE_RULE(RING_SLOT_PROGRESS, 0, &prog_style),
        IPGUI_WIDGET_STYLE_RULE(RING_SLOT_PROGRESS,
                                IPGUI_WIDGET_STATE_PRESSED, &press_style),
    };
    ipgui_widget_style_rule_t right_rules[3] = {
        IPGUI_WIDGET_STYLE_RULE(RING_SLOT_TRACK, 0, &track_style),
        IPGUI_WIDGET_STYLE_RULE(RING_SLOT_PROGRESS, 0, &prog_style),
        IPGUI_WIDGET_STYLE_RULE(RING_SLOT_PROGRESS,
                                IPGUI_WIDGET_STATE_PRESSED, &press_style),
    };

    if (ipgui_init() != IPGUI_ERR_OK)
        return 1;

    for (int i = 0; i < W * H; i++) {
        fb[i * 4 + 0] = 0x12;
        fb[i * 4 + 1] = 0x16;
        fb[i * 4 + 2] = 0x1F;
        fb[i * 4 + 3] = 0xFF;
    }

    ipgui_surf_t surf;
    surf.surf.start.x = 0; surf.surf.start.y = 0;
    surf.surf.end.x = W - 1; surf.surf.end.y = H - 1;
    surf.color = fb; surf.stride = W * 4;
    surf.pix_fmt = PIX_FMT_RGBA8888; surf.pix_size = 4;

    ipgui_style_init(&track_style, track_items, 8);
    ipgui_style_init(&prog_style, prog_items, 8);
    ipgui_style_init(&press_style, press_items, 8);
    ipgui_style_init(&badge_style, badge_items, 8);

    ipgui_style_set_arc_color(&track_style, col(0x223044));
    ipgui_style_set_arc_opacity(&track_style, 255);
    ipgui_style_set_arc_color(&prog_style, col(0x4EAAFF));
    ipgui_style_set_arc_opacity(&prog_style, 128);
    ipgui_style_set_arc_color(&press_style, col(0xFFB020));
    ipgui_style_set_arc_opacity(&press_style, 255);
    ipgui_style_set_filled_circle_color(&badge_style, col(0x22C55E));
    ipgui_style_set_filled_circle_opacity(&badge_style, 255);

    ipgui_widget_t left, right, badge;
    memset(&left, 0, sizeof(left));
    memset(&right, 0, sizeof(right));
    memset(&badge, 0, sizeof(badge));

    for (u32_t i = 0; i < 3; i++) {
        ipgui_widget_style_add(&left, &left_rules[i]);
        ipgui_widget_style_add(&right, &right_rules[i]);
    }
    ipgui_widget_style_add_state(&right, IPGUI_WIDGET_STATE_PRESSED);
    ipgui_widget_style_set(&badge, &badge_style);

    draw_arc_style(&surf, 220, 240, 120, 96, 0, 360, &left, RING_SLOT_TRACK);
    draw_arc_style(&surf, 220, 240, 120, 96, 0, 200, &left, RING_SLOT_PROGRESS);

    draw_arc_style(&surf, 580, 240, 120, 96, 0, 360, &right, RING_SLOT_TRACK);
    draw_arc_style(&surf, 580, 240, 120, 96, 0, 200, &right, RING_SLOT_PROGRESS);

    {
        ipgui_filled_circle_style_t cs;
        ipgui_widget_style_apply_filled_circle(&badge, IPGUI_WIDGET_SLOT_MAIN, &cs);
        ipgui_draw_filled_circle(&surf, NULL, 400, 420, 26, &cs);
    }

    FILE * fp = fopen("widget_style_render.raw", "wb");
    if (!fp) return 1;
    fwrite(fb, 1, sizeof(fb), fp);
    fclose(fp);
    return 0;
}
