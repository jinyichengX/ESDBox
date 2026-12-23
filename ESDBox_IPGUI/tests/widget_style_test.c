#include <stdio.h>
#include <string.h>
#include "ipgui_widget_style.h"
#include "ipgui_widget.h"
#include "ipgui_screen.h"

ipgui_scr_t main_screen;
static int g_dirty_count = 0;
static ipgui_widget_t * g_last_dirty = (ipgui_widget_t *)0;
static int g_screen_dirty_count = 0;
static ipgui_coord_t g_screen_dirty_w, g_screen_dirty_h;

void ipgui_widget_mark_dirty(ipgui_widget_t * widget)
{
    g_dirty_count++;
    g_last_dirty = widget;
}

void ipgui_dirty_rect_add_xywh(ipgui_dirty_rect_mgr_t * mgr,
                               ipgui_coord_t x, ipgui_coord_t y,
                               ipgui_coord_t w, ipgui_coord_t h)
{
    (void)mgr; (void)x; (void)y;
    g_screen_dirty_count++;
    g_screen_dirty_w = w;
    g_screen_dirty_h = h;
}

void ipgui_widget_link_init(struct widget_link_t * link)
{
    memset(link, 0, sizeof(*link));
    link->parent = link;
}

ipgui_yes_no_t ipgui_widget_link_is_root(struct widget_link_t * link)
{
    return (link && link->parent) ? IPGUI_NO : IPGUI_YES;
}



void ipgui_memset_0(void * p, u32_t n) { memset(p, 0, n); }

IPGUI_WIDGET_SLOT_DEFINE(test_track);
IPGUI_WIDGET_SLOT_DEFINE(test_text);
IPGUI_WIDGET_SLOT_DEFINE(test_progress);
IPGUI_WIDGET_SLOT_DEFINE(test_override);
#define TEST_SLOT_TRACK    IPGUI_WIDGET_SLOT_TOKEN(test_track)
#define TEST_SLOT_TEXT     IPGUI_WIDGET_SLOT_TOKEN(test_text)
#define TEST_SLOT_PROGRESS IPGUI_WIDGET_SLOT_TOKEN(test_progress)
#define TEST_SLOT_OVERRIDE IPGUI_WIDGET_SLOT_TOKEN(test_override)

static int fails = 0;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL line %d: %s\n", __LINE__, #cond); fails++; } } while (0)

static ipgui_color_t col(u32_t rgb)
{
    ipgui_color_t c;
    IPGUI_COLOR_SET(c, 255, rgb);
    return c;
}

static ipgui_style_item_t s_items[64 * 32] = {0};
static int g_style_slot = 0;


static ipgui_style_t * new_style(void)
{
    static ipgui_style_t styles[64];
    ipgui_style_t * s = &styles[g_style_slot];
    ipgui_style_init(s, &s_items[g_style_slot * 32], 32);
    g_style_slot++;
    return s;
}

static void init_widget(ipgui_widget_t * w)
{
    memset(w, 0, sizeof(*w));
    ipgui_widget_link_init(&w->link);
    w->style_rules_head = (ipgui_widget_style_rule_t *)0;
    w->style = (const ipgui_style_t *)0;
    w->style_state = IPGUI_WIDGET_STATE_NORMAL;
    w->style_theme = (const ipgui_style_t *)0;
}

int main(void)
{
    static ipgui_scr_drv_t drv;
    drv.xreso = 800;
    drv.yreso = 480;
    main_screen.drv = &drv;
    main_screen.pages[0].root.parent = (struct widget_link_t *)0;
    main_screen.pages[0].scr = &main_screen;

    /* 1. setter / dirty */
    {
        ipgui_widget_t w;
        init_widget(&w);
        ipgui_style_t * s1 = new_style();
        ipgui_style_t * s2 = new_style();
        ipgui_style_set_text_color(s1, col(0x101010));
        ipgui_style_set_text_color(s2, col(0x202020));
        ipgui_widget_style_rule_t rule1 =
            IPGUI_WIDGET_STYLE_RULE(IPGUI_WIDGET_SLOT_MAIN, 0, s1);

        g_dirty_count = 0;
        ipgui_widget_style_set(&w, s1);
        CHECK(g_dirty_count == 1 && g_last_dirty == &w);
        ipgui_widget_style_set(&w, s1);
        CHECK(g_dirty_count == 1);
        ipgui_widget_style_set(&w, s2);
        CHECK(g_dirty_count == 2);

        CHECK(ipgui_widget_style_add(&w, &rule1) == 1);
        CHECK(g_dirty_count == 3);
        CHECK(ipgui_widget_style_add(&w, &rule1) == 0); /* 重复加入应被拒绝 */
        CHECK(g_dirty_count == 3);
        {
            ipgui_widget_t other;
            init_widget(&other);
            CHECK(ipgui_widget_style_add(&other, &rule1) == 0); /* 跨控件复用应被拒绝 */
            CHECK(other.style_rules_head == (ipgui_widget_style_rule_t *)0);
        }
        ipgui_widget_style_clear_rules(&w);
        CHECK(g_dirty_count == 4);
        ipgui_widget_style_clear_rules(&w);
        CHECK(g_dirty_count == 4);
        ipgui_widget_style_add(&w, &rule1); /* 清空后可重新加入 */
        CHECK(g_dirty_count == 5);
        ipgui_widget_style_clear_rules(&w);
        CHECK(g_dirty_count == 6);

        ipgui_widget_style_set_state(&w, IPGUI_WIDGET_STATE_PRESSED);
        CHECK(g_dirty_count == 7);
        ipgui_widget_style_set_state(&w, IPGUI_WIDGET_STATE_PRESSED);
        CHECK(g_dirty_count == 7);
        ipgui_widget_style_add_state(&w, IPGUI_WIDGET_STATE_FOCUSED);
        CHECK(g_dirty_count == 8);
        CHECK(w.style_state == (IPGUI_WIDGET_STATE_PRESSED | IPGUI_WIDGET_STATE_FOCUSED));
        ipgui_widget_style_remove_state(&w, IPGUI_WIDGET_STATE_PRESSED);
        CHECK(g_dirty_count == 9);
        CHECK(w.style_state == IPGUI_WIDGET_STATE_FOCUSED);
        ipgui_widget_style_remove_state(&w, IPGUI_WIDGET_STATE_DISABLED);
        CHECK(g_dirty_count == 9);

        ipgui_widget_style_set((ipgui_widget_t *)0, s1);
        ipgui_widget_style_add((ipgui_widget_t *)0, &rule1);
        ipgui_widget_style_clear_rules((ipgui_widget_t *)0);
        ipgui_widget_style_set_state((ipgui_widget_t *)0, 0);
        ipgui_widget_style_add_state((ipgui_widget_t *)0, 0);
        ipgui_widget_style_remove_state((ipgui_widget_t *)0, 0);
    }

    /* 2. 组合状态 + 槽位匹配优先级 */
    {
        ipgui_widget_t w;
        ipgui_style_t * sp = new_style();
        ipgui_style_t * spf = new_style();
        ipgui_style_t * sd = new_style();
        ipgui_style_t * spfd = new_style();
        ipgui_style_t * sany = new_style();
        ipgui_style_t * sbase = new_style();

        ipgui_style_set_arc_color(sp, col(0x010101));
        ipgui_style_set_arc_color(spf, col(0x020202));
        ipgui_style_set_arc_color(sd, col(0x030303));
        ipgui_style_set_arc_color(spfd, col(0x040404));
        ipgui_style_set_arc_color(sany, col(0x050505));
        ipgui_style_set_arc_color(sbase, col(0x060606));

        ipgui_widget_style_rule_t rules[] = {
            IPGUI_WIDGET_STYLE_RULE(IPGUI_WIDGET_SLOT_MAIN, 0, sbase),
            IPGUI_WIDGET_STYLE_RULE(IPGUI_WIDGET_SLOT_MAIN, IPGUI_WIDGET_STATE_PRESSED, sp),
            IPGUI_WIDGET_STYLE_RULE(IPGUI_WIDGET_SLOT_ANY,
                                    IPGUI_WIDGET_STATE_PRESSED | IPGUI_WIDGET_STATE_FOCUSED, sany),
            IPGUI_WIDGET_STYLE_RULE(IPGUI_WIDGET_SLOT_MAIN,
                                    IPGUI_WIDGET_STATE_PRESSED | IPGUI_WIDGET_STATE_FOCUSED, spf),
            IPGUI_WIDGET_STYLE_RULE(IPGUI_WIDGET_SLOT_MAIN, IPGUI_WIDGET_STATE_DISABLED, sd),
            IPGUI_WIDGET_STYLE_RULE(IPGUI_WIDGET_SLOT_MAIN,
                                    IPGUI_WIDGET_STATE_PRESSED | IPGUI_WIDGET_STATE_FOCUSED |
                                    IPGUI_WIDGET_STATE_DISABLED, spfd),
        };
        init_widget(&w);
        for (u32_t i = 0; i < sizeof(rules) / sizeof(rules[0]); i++)
            ipgui_widget_style_add(&w, &rules[i]);

        ipgui_style_val_t v;
        w.style_state = 0;
        CHECK(ipgui_widget_style_get_prop(&w, IPGUI_WIDGET_SLOT_MAIN, IPGUI_ARC_COLOR, &v) == 1);
        CHECK(v.color.r == 0x06);

        w.style_state = IPGUI_WIDGET_STATE_PRESSED;
        CHECK(ipgui_widget_style_get_prop(&w, IPGUI_WIDGET_SLOT_MAIN, IPGUI_ARC_COLOR, &v) == 1);
        CHECK(v.color.r == 0x01);

        w.style_state = IPGUI_WIDGET_STATE_PRESSED | IPGUI_WIDGET_STATE_FOCUSED;
        CHECK(ipgui_widget_style_get_prop(&w, IPGUI_WIDGET_SLOT_MAIN, IPGUI_ARC_COLOR, &v) == 1);
        CHECK(v.color.r == 0x02);

        w.style_state = IPGUI_WIDGET_STATE_PRESSED | IPGUI_WIDGET_STATE_FOCUSED |
                        IPGUI_WIDGET_STATE_DISABLED;
        CHECK(ipgui_widget_style_get_prop(&w, IPGUI_WIDGET_SLOT_MAIN, IPGUI_ARC_COLOR, &v) == 1);
        CHECK(v.color.r == 0x04);

        w.style_state = IPGUI_WIDGET_STATE_DISABLED | IPGUI_WIDGET_STATE_PRESSED;
        CHECK(ipgui_widget_style_get_prop(&w, IPGUI_WIDGET_SLOT_MAIN, IPGUI_ARC_COLOR, &v) == 1);
        CHECK(v.color.r == 0x03);

        w.style_state = IPGUI_WIDGET_STATE_FOCUSED;
        CHECK(ipgui_widget_style_get_prop(&w, IPGUI_WIDGET_SLOT_MAIN, IPGUI_ARC_COLOR, &v) == 1);
        CHECK(v.color.r == 0x06);

        w.style_state = IPGUI_WIDGET_STATE_PRESSED | IPGUI_WIDGET_STATE_FOCUSED;
        CHECK(ipgui_widget_style_get_prop(&w, TEST_SLOT_TRACK, IPGUI_ARC_COLOR, &v) == 1);
        CHECK(v.color.r == 0x05);
    }

    /* 3. 本地样式 / 基础绑定 / 状态样式顺序 */
    {
        ipgui_widget_t w;
        ipgui_style_t * state_s = new_style();
        ipgui_style_t * local_s = new_style();
        ipgui_style_t * base_s = new_style();
        ipgui_style_set_filled_circle_color(state_s, col(0x111111));
        ipgui_style_set_filled_circle_color(local_s, col(0x222222));
        ipgui_style_set_filled_circle_color(base_s, col(0x333333));
        ipgui_style_set_filled_circle_opacity(local_s, 120);
        ipgui_style_set_filled_circle_blend_mode(base_s, IPGUI_BLEND_NORMAL);

        ipgui_widget_style_rule_t rules[] = {
            IPGUI_WIDGET_STYLE_RULE(IPGUI_WIDGET_SLOT_MAIN, 0, base_s),
            IPGUI_WIDGET_STYLE_RULE(IPGUI_WIDGET_SLOT_MAIN, IPGUI_WIDGET_STATE_PRESSED, state_s),
        };
        init_widget(&w);
        ipgui_widget_style_set(&w, local_s);
        for (u32_t i = 0; i < sizeof(rules) / sizeof(rules[0]); i++)
            ipgui_widget_style_add(&w, &rules[i]);
        w.style_state = IPGUI_WIDGET_STATE_PRESSED;

        ipgui_filled_circle_style_t fs;
        ipgui_widget_style_apply_filled_circle(&w, IPGUI_WIDGET_SLOT_MAIN, &fs);
        CHECK(fs.paint.src.color.r == 0x11);
        CHECK(fs.opacity == 120);
        CHECK(fs.blend_mode == IPGUI_BLEND_NORMAL);
    }

    /* 4. 父链继承 */
    {
        ipgui_widget_t gp, p, c;
        init_widget(&gp);
        init_widget(&p);
        init_widget(&c);
        gp.link.parent = &main_screen.pages[0].root;
        p.link.parent  = &gp.link;
        c.link.parent  = &p.link;

        ipgui_style_t * p_style = new_style();
        ipgui_style_set_text_color(p_style, col(0xA1B2C3));
        ipgui_style_set_text_font(p_style, (const ipgui_font_t *)0x1234);
        ipgui_style_set_text_line_spacing(p_style, 9);
        ipgui_style_set_text_shadow_blur(p_style, 7);
        ipgui_style_set_arc_color(p_style, col(0x999999));
        ipgui_widget_style_set(&p, p_style);

        ipgui_style_val_t v;
        CHECK(ipgui_widget_style_get_prop(&c, IPGUI_WIDGET_SLOT_MAIN, IPGUI_TEXT_COLOR, &v) == 1);
        CHECK(v.color.r == 0xA1 && v.color.g == 0xB2 && v.color.b == 0xC3);
        CHECK(ipgui_widget_style_get_prop(&c, IPGUI_WIDGET_SLOT_MAIN, IPGUI_TEXT_FONT, &v) == 1);
        CHECK(v.font == (const ipgui_font_t *)0x1234);
        CHECK(ipgui_widget_style_get_prop(&c, IPGUI_WIDGET_SLOT_MAIN, IPGUI_TEXT_LINE_SPACING, &v) == 1);
        CHECK(v.val3 == 9);
        CHECK(ipgui_widget_style_get_prop(&c, IPGUI_WIDGET_SLOT_MAIN, IPGUI_TEXT_SHADOW_BLUR, &v) == 1);
        CHECK(v.val1 == 7);
        CHECK(ipgui_widget_style_get_prop(&c, IPGUI_WIDGET_SLOT_MAIN, IPGUI_ARC_COLOR, &v) == 0);

        ipgui_style_t * gp_style = new_style();
        ipgui_style_set_text_opacity(gp_style, 77);
        ipgui_widget_style_set(&gp, gp_style);
        CHECK(ipgui_widget_style_get_prop(&c, IPGUI_WIDGET_SLOT_MAIN, IPGUI_TEXT_OPACITY, &v) == 1);
        CHECK(v.val2 == 77);

        ipgui_widget_style_set(&p, (const ipgui_style_t *)0);
        ipgui_style_t * p_text = new_style();
        ipgui_style_set_text_color(p_text, col(0x445566));
        ipgui_widget_style_rule_t prule =
            IPGUI_WIDGET_STYLE_RULE(TEST_SLOT_TEXT, 0, p_text);
        ipgui_widget_style_add(&p, &prule);
        CHECK(ipgui_widget_style_get_prop(&c, IPGUI_WIDGET_SLOT_MAIN, IPGUI_TEXT_COLOR, &v) == 1);
        CHECK(v.color.r == 0x44 && v.color.g == 0x55 && v.color.b == 0x66);

        ipgui_style_t * c_style = new_style();
        ipgui_style_set_text_color(c_style, col(0x778899));
        ipgui_widget_style_set(&c, c_style);
        CHECK(ipgui_widget_style_get_prop(&c, IPGUI_WIDGET_SLOT_MAIN, IPGUI_TEXT_COLOR, &v) == 1);
        CHECK(v.color.r == 0x77);
    }

    /* 5. 默认值 / 非法属性 / NULL */
    {
        ipgui_widget_t w;
        init_widget(&w);
        ipgui_style_val_t v;
        memset(&v, 0x5A, sizeof(v));
        CHECK(ipgui_widget_style_get_prop(&w, IPGUI_WIDGET_SLOT_MAIN, IPGUI_ARC_OPACITY, &v) == 0);
        CHECK(v.val2 == 255);
        CHECK(ipgui_widget_style_get_prop(&w, IPGUI_WIDGET_SLOT_MAIN,
                                          (ipgui_style_prop_t)IPGUI_STYLE_PROP_MAX, &v) == 0);
        CHECK(v.val1 == 0 && v.val2 == 0);
        ipgui_widget_style_get_prop(&w, IPGUI_WIDGET_SLOT_MAIN, IPGUI_ARC_OPACITY, (ipgui_style_val_t *)0);
        CHECK(ipgui_widget_style_get_prop((const ipgui_widget_t *)0, TEST_SLOT_PROGRESS,
                                          IPGUI_FILLED_CIRCLE_COLOR, &v) == 0);
        CHECK(v.color.r == 0);
        CHECK(ipgui_widget_style_get_prop((const ipgui_widget_t *)0, TEST_SLOT_PROGRESS,
                                          IPGUI_ARC_OPACITY, &v) == 0);
        CHECK(v.val2 == 255);
    }

    /* 7. 12 个 apply_* 组装 */
    {
        ipgui_widget_t w;
        init_widget(&w);
        ipgui_style_t * s = new_style();
        ipgui_widget_style_set(&w, s);

        ipgui_style_set_box_left_padding(s, 1);
        ipgui_style_set_box_right_padding(s, 2);
        ipgui_style_set_box_top_padding(s, 3);
        ipgui_style_set_box_bottom_padding(s, 4);
        ipgui_style_set_box_left_top_radius(s, 5);
        ipgui_style_set_box_left_bottom_radius(s, 6);
        ipgui_style_set_box_right_top_radius(s, 7);
        ipgui_style_set_box_right_bottom_radius(s, 8);

        ipgui_style_set_box_bg_color(s, col(0x123456));
        ipgui_style_set_box_bg_opacity(s, 111);
        ipgui_style_set_box_border_width(s, 9);
        ipgui_style_set_box_border_color(s, col(0x654321));
        ipgui_style_set_box_shadow_blur(s, 10);
        ipgui_style_set_box_shadow_spread(s, 11);
        ipgui_style_set_box_shadow_offset_x(s, 12);
        ipgui_style_set_box_shadow_offset_y(s, 13);

        ipgui_style_set_arc_color(s, col(0xAABBCC));
        ipgui_style_set_arc_sep_type(s, IPGUI_ARC_ENDPOINT_TYPE_ROUND);
        ipgui_style_set_arc_eep_type(s, IPGUI_ARC_ENDPOINT_TYPE_ROUND);
        ipgui_style_set_line_width(s, 14);
        ipgui_style_set_line_cap(s, IPGUI_LINE_CAP_ROUND);
        ipgui_style_set_triangle_color(s, col(0x112233));
        ipgui_style_set_image_opacity(s, 88);
        ipgui_style_set_icon_color(s, col(0x445566));
        ipgui_style_set_filled_circle_color(s, col(0x778899));
        ipgui_style_set_text_font(s, (const ipgui_font_t *)0x5678);
        ipgui_style_set_text_color(s, col(0x998877));
        ipgui_style_set_text_line_spacing(s, 15);
        ipgui_style_set_text_shadow_color(s, col(0x554433));
        ipgui_style_set_text_shadow_blur(s, 16);
        ipgui_style_set_text_shadow_offset_x(s, 17);
        ipgui_style_set_text_shadow_offset_y(s, 18);
        ipgui_style_set_text_shadow_quality(s, IPGUI_TEXT_SHADOW_QUALITY_LOW);

        ipgui_box_style_t bs;
        ipgui_box_bg_style_t bgs;
        ipgui_box_border_style_t bds;
        ipgui_box_outer_shadow_style_t shs;
        ipgui_arc_style_t as;
        ipgui_line_style_t ls;
        ipgui_triangle_style_t ts;
        ipgui_image_draw_style_t ims;
        ipgui_draw_icon_style_t ics;
        ipgui_filled_circle_style_t fcs;
        ipgui_font_style_t fts;
        ipgui_text_shadow_style_t tss;

        ipgui_widget_style_apply_box_shape(&w, IPGUI_WIDGET_SLOT_MAIN, &bs);
        CHECK(bs.left_padding == 1 && bs.right_padding == 2 && bs.top_padding == 3 &&
              bs.bottom_padding == 4 && bs.left_top_radius == 5 &&
              bs.left_bottom_radius == 6 && bs.right_top_radius == 7 &&
              bs.right_bottom_radius == 8);

        ipgui_widget_style_apply_box_bg(&w, IPGUI_WIDGET_SLOT_MAIN, &bgs);
        CHECK(bgs.opacity == 111 && bgs.paint.type == IPGUI_PAINT_COLOR &&
              bgs.paint.src.color.r == 0x12 && bgs.paint.src.color.b == 0x56);

        ipgui_widget_style_apply_box_border(&w, IPGUI_WIDGET_SLOT_MAIN, &bds);
        CHECK(bds.width == 9 && bds.paint.src.color.r == 0x65);

        ipgui_widget_style_apply_box_shadow(&w, IPGUI_WIDGET_SLOT_MAIN, &shs);
        CHECK(shs.blur == 10 && shs.spread == 11 && shs.offset_x == 12 && shs.offset_y == 13);
        CHECK(shs.opacity == 255);

        ipgui_widget_style_apply_arc(&w, IPGUI_WIDGET_SLOT_MAIN, &as);
        CHECK(as.paint.src.color.r == 0xAA && as.opacity == 255);
        CHECK(as.sep_type == IPGUI_ARC_ENDPOINT_TYPE_ROUND &&
              as.eep_type == IPGUI_ARC_ENDPOINT_TYPE_ROUND);

        ipgui_widget_style_apply_line(&w, IPGUI_WIDGET_SLOT_MAIN, &ls);
        CHECK(ls.width == 14 && ls.cap == IPGUI_LINE_CAP_ROUND);

        ipgui_widget_style_apply_triangle(&w, IPGUI_WIDGET_SLOT_MAIN, &ts);
        CHECK(ts.paint.src.color.r == 0x11 && ts.paint.src.color.g == 0x22);

        ipgui_widget_style_apply_image(&w, IPGUI_WIDGET_SLOT_MAIN, &ims);
        CHECK(ims.opacity == 88);

        ipgui_widget_style_apply_icon(&w, IPGUI_WIDGET_SLOT_MAIN, &ics);
        CHECK(ics.paint.src.color.r == 0x44 && ics.paint.src.color.g == 0x55);

        ipgui_widget_style_apply_filled_circle(&w, IPGUI_WIDGET_SLOT_MAIN, &fcs);
        CHECK(fcs.paint.src.color.r == 0x77 && fcs.paint.src.color.g == 0x88);

        ipgui_widget_style_apply_text(&w, IPGUI_WIDGET_SLOT_MAIN, &fts);
        CHECK(fts.font == (const ipgui_font_t *)0x5678);
        CHECK(fts.paint.src.color.r == 0x99 && fts.line_spacing == 15);

        ipgui_widget_style_apply_text_shadow(&w, IPGUI_WIDGET_SLOT_MAIN, &tss);
        CHECK(tss.color.r == 0x55 && tss.blur == 16 &&
              tss.offset_x == 17 && tss.offset_y == 18);

        ipgui_widget_style_apply_box_shape(&w, 0, (ipgui_box_style_t *)0);
        ipgui_widget_style_apply_box_bg(&w, 0, (ipgui_box_bg_style_t *)0);
        ipgui_widget_style_apply_box_border(&w, 0, (ipgui_box_border_style_t *)0);
        ipgui_widget_style_apply_box_shadow(&w, 0, (ipgui_box_outer_shadow_style_t *)0);
        ipgui_widget_style_apply_arc(&w, 0, (ipgui_arc_style_t *)0);
        ipgui_widget_style_apply_line(&w, 0, (ipgui_line_style_t *)0);
        ipgui_widget_style_apply_triangle(&w, 0, (ipgui_triangle_style_t *)0);
        ipgui_widget_style_apply_image(&w, 0, (ipgui_image_draw_style_t *)0);
        ipgui_widget_style_apply_icon(&w, 0, (ipgui_draw_icon_style_t *)0);
        ipgui_widget_style_apply_filled_circle(&w, 0, (ipgui_filled_circle_style_t *)0);
        ipgui_widget_style_apply_text(&w, 0, (ipgui_font_style_t *)0);
        ipgui_widget_style_apply_text_shadow(&w, 0, (ipgui_text_shadow_style_t *)0);
    }

    /* 8. 父样式变化时子树一并标脏（含多子节点、多层级） */
    {
        ipgui_widget_t p, c, c2, gc;
        ipgui_style_t * s = new_style();
        init_widget(&p);
        init_widget(&c);
        init_widget(&c2);
        init_widget(&gc);

        c.link.parent  = &p.link;
        c2.link.parent = &p.link;
        p.link.first_child = &c.link;
        c.link.sib_next  = &c2.link;
        c.link.sib_prev  = &c2.link;
        c2.link.sib_next = &c.link;
        c2.link.sib_prev = &c.link;

        gc.link.parent = &c.link;
        c.link.first_child = &gc.link;
        gc.link.sib_next  = &gc.link;
        gc.link.sib_prev  = &gc.link;

        g_dirty_count = 0;
        ipgui_widget_style_set(&p, s);
        CHECK(g_dirty_count == 4); /* p + c + c2 + gc */
        ipgui_widget_style_set_state(&p, IPGUI_WIDGET_STATE_PRESSED);
        CHECK(g_dirty_count == 8);
    }

    /* 9. 渲染期临时样式作用域 */
    {
        ipgui_widget_t w;
        ipgui_style_t * base = new_style();
        ipgui_style_t * temp = new_style();
        ipgui_widget_style_scope_t scope;
        ipgui_style_val_t v;

        ipgui_style_set_arc_color(base, col(0x101010));
        ipgui_style_set_arc_color(temp, col(0x202020));
        init_widget(&w);
        ipgui_widget_style_set(&w, base);

        CHECK(ipgui_widget_style_get_prop(&w, TEST_SLOT_OVERRIDE, IPGUI_ARC_COLOR, &v) == 1);
        CHECK(v.color.r == 0x10);

        ipgui_widget_style_scope_begin(&scope, &w, temp);
        CHECK(ipgui_widget_style_get_prop(&w, TEST_SLOT_OVERRIDE, IPGUI_ARC_COLOR, &v) == 1);
        CHECK(v.color.r == 0x20);
        ipgui_widget_style_scope_end(&scope);
        CHECK(ipgui_widget_style_get_prop(&w, TEST_SLOT_OVERRIDE, IPGUI_ARC_COLOR, &v) == 1);
        CHECK(v.color.r == 0x10);
    }

    /* 9. 同级规则后添加的优先 */
    {
        ipgui_widget_t w;
        ipgui_style_t * a = new_style();
        ipgui_style_t * b = new_style();
        ipgui_widget_style_rule_t ra, rb;
        ipgui_style_val_t v;

        ipgui_style_set_arc_color(a, col(0x707070));
        ipgui_style_set_arc_color(b, col(0x808080));
        init_widget(&w);
        ipgui_widget_style_rule_init((ipgui_widget_style_rule_t *)0,
                                     TEST_SLOT_OVERRIDE, 0, a);
        ipgui_widget_style_rule_init(&ra, TEST_SLOT_OVERRIDE, 0, a);
        ipgui_widget_style_rule_init(&rb, TEST_SLOT_OVERRIDE, 0, b);
        ipgui_widget_style_add(&w, &ra);
        ipgui_widget_style_add(&w, &rb);
        CHECK(ipgui_widget_style_get_prop(&w, TEST_SLOT_OVERRIDE, IPGUI_ARC_COLOR, &v) == 1);
        CHECK(v.color.r == 0x80);
        ipgui_widget_style_remove_rule(&w, &rb);
        CHECK(ipgui_widget_style_get_prop(&w, TEST_SLOT_OVERRIDE, IPGUI_ARC_COLOR, &v) == 1);
        CHECK(v.color.r == 0x70);
    }

    /* 9b. 自定义状态位规则 */
    {
        ipgui_widget_t w;
        ipgui_style_t * cs = new_style();
        ipgui_widget_style_rule_t r;
        ipgui_style_val_t v;
        ipgui_widget_state_t custom =
            (ipgui_widget_state_t)IPGUI_WIDGET_STATE_USER;

        ipgui_style_set_arc_color(cs, col(0x909090));
        init_widget(&w);
        ipgui_widget_style_rule_init(&r, TEST_SLOT_OVERRIDE, custom, cs);
        ipgui_widget_style_add(&w, &r);

        CHECK(ipgui_widget_style_get_prop(&w, TEST_SLOT_OVERRIDE,
                                          IPGUI_ARC_COLOR, &v) == 0);
        ipgui_widget_style_add_state(&w, custom);
        CHECK(ipgui_widget_style_get_prop(&w, TEST_SLOT_OVERRIDE,
                                          IPGUI_ARC_COLOR, &v) == 1);
        CHECK(v.color.r == 0x90);
    }

    /* 10. 槽位基础规则覆盖全局默认样式，其他槽位仍用默认样式 */
    {
        ipgui_widget_t w;
        ipgui_style_t * def = new_style();
        ipgui_style_t * slot_style = new_style();
        ipgui_widget_style_rule_t rule;
        ipgui_style_val_t v;

        ipgui_style_set_arc_color(def, col(0x555555));
        ipgui_style_set_arc_color(slot_style, col(0x666666));
        init_widget(&w);
        ipgui_widget_style_set(&w, def);
        ipgui_widget_style_rule_init(&rule, TEST_SLOT_OVERRIDE, 0, slot_style);
        ipgui_widget_style_add(&w, &rule);

        CHECK(ipgui_widget_style_get_prop(&w, TEST_SLOT_OVERRIDE,
                                          IPGUI_ARC_COLOR, &v) == 1);
        CHECK(v.color.r == 0x66);
        CHECK(ipgui_widget_style_get_prop(&w, IPGUI_WIDGET_SLOT_MAIN,
                                          IPGUI_ARC_COLOR, &v) == 1);
        CHECK(v.color.r == 0x55);

        /* 默认样式清除后回退默认值 */
        {
            ipgui_widget_style_set(&w, (const ipgui_style_t *)0);
            CHECK(ipgui_widget_style_get_prop(&w, IPGUI_WIDGET_SLOT_MAIN,
                                              IPGUI_ARC_COLOR, &v) == 0);
            ipgui_widget_style_set(&w, def);
        }

        /* 移除规则后回退到默认样式，且可重新添加到别的控件 */
        CHECK(ipgui_widget_style_remove_rule(&w, &rule) == 1);
        CHECK(ipgui_widget_style_remove_rule(&w, &rule) == 0);
        CHECK(ipgui_widget_style_get_prop(&w, TEST_SLOT_OVERRIDE,
                                          IPGUI_ARC_COLOR, &v) == 1);
        CHECK(v.color.r == 0x55);
        {
            ipgui_widget_t other;
            init_widget(&other);
            ipgui_widget_style_add(&other, &rule);
            CHECK(ipgui_widget_style_get_prop(&other, TEST_SLOT_OVERRIDE,
                                              IPGUI_ARC_COLOR, &v) == 1);
            CHECK(v.color.r == 0x66);
            ipgui_widget_style_clear_rules(&other);
        }

        /* reset 后恢复初始状态且规则节点可复用 */
        ipgui_widget_style_add(&w, &rule);
        ipgui_widget_style_set_state(&w, IPGUI_WIDGET_STATE_PRESSED);
        ipgui_widget_style_reset(&w);
        CHECK(w.style == (const ipgui_style_t *)0);
        CHECK(w.style_rules_head == (ipgui_widget_style_rule_t *)0);
        CHECK(w.style_state == IPGUI_WIDGET_STATE_NORMAL);
        CHECK(ipgui_widget_style_get_prop(&w, TEST_SLOT_OVERRIDE,
                                          IPGUI_ARC_COLOR, &v) == 0);
        CHECK(ipgui_widget_style_add(&w, &rule) == 1); /* reset 后节点可复用 */
        CHECK(ipgui_widget_style_get_prop(&w, TEST_SLOT_OVERRIDE,
                                          IPGUI_ARC_COLOR, &v) == 1);
        CHECK(v.color.r == 0x66);
    }

    /* 10b. add 非法参数安全返回 */
    {
        ipgui_widget_t w;
        ipgui_widget_style_rule_t r;
        init_widget(&w);
        ipgui_widget_style_rule_init(&r, TEST_SLOT_OVERRIDE, 0,
                                     (const ipgui_style_t *)0);
        CHECK(ipgui_widget_style_add(&w, &r) == 0);      /* 无样式 */
        CHECK(ipgui_widget_style_add(&w, (ipgui_widget_style_rule_t *)0) == 0);
        CHECK(ipgui_widget_style_add((ipgui_widget_t *)0, &r) == 0);
        CHECK(ipgui_widget_style_remove_rule(&w, &r) == 0);
        CHECK(ipgui_widget_style_remove_rule(&w, (ipgui_widget_style_rule_t *)0) == 0);
    }

    /* 11. 嵌套样式作用域 */
    {
        ipgui_widget_t w;
        ipgui_style_t * s0 = new_style();
        ipgui_style_t * s1 = new_style();
        ipgui_style_t * s2 = new_style();
        ipgui_widget_style_scope_t sc1, sc2;
        ipgui_style_val_t v;

        ipgui_style_set_arc_color(s0, col(0x010101));
        ipgui_style_set_arc_color(s1, col(0x020202));
        ipgui_style_set_arc_color(s2, col(0x030303));
        init_widget(&w);
        ipgui_widget_style_set(&w, s0);

        ipgui_widget_style_scope_begin(&sc1, &w, s1);
        CHECK(ipgui_widget_style_get_prop(&w, IPGUI_WIDGET_SLOT_MAIN, IPGUI_ARC_COLOR, &v) == 1);
        CHECK(v.color.r == 0x02);
        ipgui_widget_style_scope_begin(&sc2, &w, s2);
        CHECK(ipgui_widget_style_get_prop(&w, IPGUI_WIDGET_SLOT_MAIN, IPGUI_ARC_COLOR, &v) == 1);
        CHECK(v.color.r == 0x03);
        ipgui_widget_style_scope_end(&sc2);
        CHECK(ipgui_widget_style_get_prop(&w, IPGUI_WIDGET_SLOT_MAIN, IPGUI_ARC_COLOR, &v) == 1);
        CHECK(v.color.r == 0x02);
        ipgui_widget_style_scope_end(&sc1);
        CHECK(ipgui_widget_style_get_prop(&w, IPGUI_WIDGET_SLOT_MAIN, IPGUI_ARC_COLOR, &v) == 1);
        CHECK(v.color.r == 0x01);
    }

    /* 12. 渐变画刷类型和透明度经控件样式传递 */
    {
        ipgui_widget_t w;
        ipgui_style_t * s = new_style();
        ipgui_box_bg_style_t bg;

        init_widget(&w);
        ipgui_widget_style_set(&w, s);
        ipgui_style_set_box_bg_paint_type(s, IPGUI_PAINT_GRADIENT);
        ipgui_style_set_box_bg_opacity(s, 200);

        ipgui_widget_style_apply_box_bg(&w, IPGUI_WIDGET_SLOT_MAIN, &bg);
        CHECK(bg.opacity == 200);
        CHECK(bg.paint.type == IPGUI_PAINT_GRADIENT);
    }

    /* 13. 随机规则匹配对照参考实现 */
    {
        u32_t seed = 0x12345678u;
        ipgui_widget_slot_t slots[3];
        slots[0] = IPGUI_WIDGET_SLOT_MAIN;
        slots[1] = IPGUI_WIDGET_SLOT_ANY;
        slots[2] = TEST_SLOT_OVERRIDE;

        static ipgui_style_item_t ritems[8][4];
        static ipgui_style_t rstyles[8];

        for (int iter = 0; iter < 1000; iter++) {
            ipgui_widget_t w;
            ipgui_widget_style_rule_t rules[8];
            ipgui_widget_state_t masks[8];
            ipgui_widget_slot_t rslots[8];
            int n = 0;

            init_widget(&w);
            for (int i = 0; i < 8; i++) {
                seed = seed * 1103515245u + 12345u;
                int cnt = (int)((seed >> 16) % 5u);
                masks[i] = 0;
                if (cnt >= 1) masks[i] |= IPGUI_WIDGET_STATE_PRESSED;
                if (cnt >= 2) masks[i] |= IPGUI_WIDGET_STATE_FOCUSED;
                if (cnt >= 3) masks[i] |= IPGUI_WIDGET_STATE_DISABLED;
                if (cnt >= 4) masks[i] |= IPGUI_WIDGET_STATE_USER;
                rslots[i] = slots[(seed >> 8) % 3u];
                ipgui_style_init(&rstyles[i], ritems[i], 4);
                ipgui_style_set_arc_color(&rstyles[i], col((u32_t)(i + 0x10) << 16));
                ipgui_widget_style_rule_init(&rules[i], rslots[i], masks[i], &rstyles[i]);
                ipgui_widget_style_add(&w, &rules[i]);
                n++;
            }
            ipgui_widget_state_t active = 0;
            seed = seed * 1103515245u + 12345u;
            if (seed & 1u) active |= IPGUI_WIDGET_STATE_PRESSED;
            if (seed & 2u) active |= IPGUI_WIDGET_STATE_FOCUSED;
            if (seed & 4u) active |= IPGUI_WIDGET_STATE_DISABLED;
            if (seed & 8u) active |= IPGUI_WIDGET_STATE_USER;
            w.style_state = active;

            ipgui_widget_slot_t query = slots[(seed >> 4) % 2u]; /* MAIN 或 ANY */
            int best = -1;
            int best_bits = -1, best_prio = -1, best_exact = -1;
            for (int i = n - 1; i >= 0; i--) { /* 新规则到旧规则 */
                int bits = 0, prio = 0, exact;

                if (query != IPGUI_WIDGET_SLOT_ANY &&
                    rslots[i] != query && rslots[i] != IPGUI_WIDGET_SLOT_ANY)
                    continue;
                if ((active & masks[i]) != masks[i])
                    continue;
                if (masks[i] != 0) {
                    for (int b = 0; b < 16; b++) if (masks[i] & (1u << b)) bits++;
                    if (masks[i] & IPGUI_WIDGET_STATE_DISABLED) prio = 5;
                    else if (masks[i] & IPGUI_WIDGET_STATE_PRESSED) prio = 4;
                    else if (masks[i] & IPGUI_WIDGET_STATE_FOCUSED) prio = 3;
                }
                exact = (rslots[i] == query) ? 1 : 0;
                if (best < 0 ||
                    bits > best_bits ||
                    (bits == best_bits && prio > best_prio) ||
                    (bits == best_bits && prio == best_prio && exact > best_exact)) {
                    best = i; best_bits = bits; best_prio = prio; best_exact = exact;
                }
            }
            ipgui_style_val_t v;
            s32_t got = ipgui_widget_style_get_prop(&w, query, IPGUI_ARC_COLOR, &v);
            if (best >= 0) {
                CHECK(got == 1);
                CHECK(v.color.r == (u8_t)(best + 0x10));
            } else {
                CHECK(got == 0);
            }
        }
    }

    /* 14. 继承属性直接用于 apply_text，及 widget 为空时的默认参数 */
    {
        ipgui_widget_t p, c;
        ipgui_style_t * ps = new_style();
        ipgui_font_style_t fs;
        ipgui_arc_style_t as;

        ipgui_style_set_text_color(ps, col(0x123456));
        ipgui_style_set_text_opacity(ps, 180);
        init_widget(&p);
        init_widget(&c);
        c.link.parent = &p.link;
        ipgui_widget_style_set(&p, ps);

        ipgui_widget_style_apply_text(&c, IPGUI_WIDGET_SLOT_MAIN, &fs);
        CHECK(fs.paint.src.color.r == 0x12 && fs.paint.src.color.g == 0x34 &&
              fs.paint.src.color.b == 0x56);
        CHECK(fs.opacity == 180);

        ipgui_widget_style_apply_arc((const ipgui_widget_t *)0,
                                     IPGUI_WIDGET_SLOT_MAIN, &as);
        CHECK(as.opacity == 255);
        CHECK(as.paint.type == IPGUI_PAINT_COLOR);
    }

    /* 15. 移除中间规则后前后规则仍有效 */
    {
        ipgui_widget_t w;
        ipgui_style_t * s0 = new_style();
        ipgui_style_t * s1 = new_style();
        ipgui_style_t * s2 = new_style();
        ipgui_widget_style_rule_t r0, r1, r2;
        ipgui_style_val_t v;

        ipgui_style_set_arc_color(s0, col(0x111111));
        ipgui_style_set_arc_color(s1, col(0x222222));
        ipgui_style_set_arc_color(s2, col(0x333333));
        init_widget(&w);
        ipgui_widget_style_rule_init(&r0, TEST_SLOT_OVERRIDE, IPGUI_WIDGET_STATE_PRESSED, s0);
        ipgui_widget_style_rule_init(&r1, TEST_SLOT_OVERRIDE, IPGUI_WIDGET_STATE_PRESSED, s1);
        ipgui_widget_style_rule_init(&r2, TEST_SLOT_OVERRIDE, IPGUI_WIDGET_STATE_PRESSED, s2);
        ipgui_widget_style_add(&w, &r0);
        ipgui_widget_style_add(&w, &r1);
        ipgui_widget_style_add(&w, &r2);
        w.style_state = IPGUI_WIDGET_STATE_PRESSED;

        CHECK(ipgui_widget_style_get_prop(&w, TEST_SLOT_OVERRIDE, IPGUI_ARC_COLOR, &v) == 1);
        CHECK(v.color.r == 0x33); /* 后添加 r2 胜出 */
        CHECK(ipgui_widget_style_remove_rule(&w, &r1) == 1);
        CHECK(ipgui_widget_style_get_prop(&w, TEST_SLOT_OVERRIDE, IPGUI_ARC_COLOR, &v) == 1);
        CHECK(v.color.r == 0x33);
        CHECK(ipgui_widget_style_remove_rule(&w, &r2) == 1);
        CHECK(ipgui_widget_style_get_prop(&w, TEST_SLOT_OVERRIDE, IPGUI_ARC_COLOR, &v) == 1);
        CHECK(v.color.r == 0x11);
        CHECK(ipgui_widget_style_remove_rule(&w, &r1) == 0);
    }

    /* 16. 主题/预设样式表层：继承 > 主题 > 默认值；规则/局部样式 > 主题 */
    {
        ipgui_widget_t root, p, c;
        ipgui_style_t * theme_root = new_style();
        ipgui_style_t * theme_child = new_style();
        ipgui_style_t * p_local = new_style();
        ipgui_style_t * c_state = new_style();
        ipgui_widget_style_rule_t c_rule;
        ipgui_style_val_t v;
        ipgui_font_style_t fs;
        ipgui_arc_style_t as;

        ipgui_style_set_text_color(theme_root, col(0x121212));
        ipgui_style_set_arc_color(theme_root, col(0x343434));
        ipgui_style_set_arc_color(theme_child, col(0xBCBCBC));
        ipgui_style_set_text_color(p_local, col(0x565656));
        ipgui_style_set_arc_color(c_state, col(0x787878));

        init_widget(&root);
        init_widget(&p);
        init_widget(&c);
        p.link.parent = &root.link;
        c.link.parent = &p.link;
        root.link.first_child = &p.link;
        p.link.first_child = &c.link;

        g_dirty_count = 0;
        ipgui_widget_style_set_theme(&root, theme_root);
        CHECK(g_dirty_count >= 3); /* 根 + 子树全部标脏 */
        ipgui_widget_style_set_theme(&root, theme_root);
        CHECK(root.style_theme == theme_root);

        /* 无显式样式时：非继承属性也能从主题取到 */
        CHECK(ipgui_widget_style_get_prop(&c, IPGUI_WIDGET_SLOT_MAIN,
                                          IPGUI_TEXT_COLOR, &v) == 1);
        CHECK(v.color.r == 0x12);
        CHECK(ipgui_widget_style_get_prop(&c, IPGUI_WIDGET_SLOT_MAIN,
                                          IPGUI_ARC_COLOR, &v) == 1);
        CHECK(v.color.r == 0x34);
        ipgui_widget_style_apply_arc(&c, IPGUI_WIDGET_SLOT_MAIN, &as);
        CHECK(as.paint.src.color.r == 0x34);

        /* 父控件局部样式继承优先于主题 */
        ipgui_widget_style_set(&p, p_local);
        CHECK(ipgui_widget_style_get_prop(&c, IPGUI_WIDGET_SLOT_MAIN,
                                          IPGUI_TEXT_COLOR, &v) == 1);
        CHECK(v.color.r == 0x56);
        ipgui_widget_style_apply_text(&c, IPGUI_WIDGET_SLOT_MAIN, &fs);
        CHECK(fs.paint.src.color.r == 0x56);
        CHECK(ipgui_widget_style_get_prop(&c, IPGUI_WIDGET_SLOT_MAIN,
                                          IPGUI_ARC_COLOR, &v) == 1);
        CHECK(v.color.r == 0x34);

        /* 子控件规则/状态优先于父继承和主题 */
        ipgui_widget_style_rule_init(&c_rule, IPGUI_WIDGET_SLOT_MAIN,
                                     IPGUI_WIDGET_STATE_PRESSED, c_state);
        ipgui_widget_style_add(&c, &c_rule);
        ipgui_widget_style_set_state(&c, IPGUI_WIDGET_STATE_PRESSED);
        CHECK(ipgui_widget_style_get_prop(&c, IPGUI_WIDGET_SLOT_MAIN,
                                          IPGUI_ARC_COLOR, &v) == 1);
        CHECK(v.color.r == 0x78);
        ipgui_widget_style_apply_arc(&c, IPGUI_WIDGET_SLOT_MAIN, &as);
        CHECK(as.paint.src.color.r == 0x78);

        /* 子控件主题只覆盖部分属性，其余属性继续向父级主题表回退 */
        ipgui_widget_style_set_theme(&c, theme_child);
        CHECK(ipgui_widget_style_get_prop(&c, IPGUI_WIDGET_SLOT_MAIN,
                                          IPGUI_TEXT_COLOR, &v) == 1);
        CHECK(v.color.r == 0x56); /* 仍由父继承胜出 */
        ipgui_widget_style_remove_rule(&c, &c_rule);
        ipgui_widget_style_set_state(&c, IPGUI_WIDGET_STATE_NORMAL);
        CHECK(ipgui_widget_style_get_prop(&c, IPGUI_WIDGET_SLOT_MAIN,
                                          IPGUI_ARC_COLOR, &v) == 1);
        CHECK(v.color.r == 0xBC); /* 子主题覆盖父主题 */
        ipgui_widget_style_set(&p, (const ipgui_style_t *)0);
        ipgui_widget_style_set_theme(&c, (const ipgui_style_t *)0);
        CHECK(ipgui_widget_style_get_prop(&c, IPGUI_WIDGET_SLOT_MAIN,
                                          IPGUI_TEXT_COLOR, &v) == 1);
        CHECK(v.color.r == 0x12); /* 回退到父级(root)主题表 */

        /* reset 清空主题并标脏 */
        ipgui_widget_style_reset(&root);
        CHECK(root.style_theme == (const ipgui_style_t *)0);
        CHECK(ipgui_widget_style_get_prop(&c, IPGUI_WIDGET_SLOT_MAIN,
                                          IPGUI_ARC_COLOR, &v) == 0);
        CHECK(v.color.r == 0);
    }

    printf(fails ? "FAILED %d\n" : "ALL OK\n", fails);
    return fails ? 1 : 0;
}
