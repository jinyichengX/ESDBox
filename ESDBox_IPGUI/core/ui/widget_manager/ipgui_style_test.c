// /*
//  * style_probe · 用 ipgui_style_t 驱动 gfx 图元画一张界面
//  *
//  * 不依赖窗口系统：渲染到一块 BGRA8888 内存，最后写 24-bit BMP。
//  * 同时跑一遍 set / get / merge / remove 的断言，验证样式容器本身可用。
//  */

// #include <stdio.h>
// #include <stdlib.h>
// #include <string.h>

// #include "ipgui_core.h"
// #include "ipgui_memory.h"
// #include "ipgui_style.h"
// #include "ipgui_blend_color.h"
// #include "ipgui_draw_box_background.h"
// #include "ipgui_draw_box_border.h"
// #include "ipgui_draw_box_shadow.h"
// #include "ipgui_draw_line.h"
// #include "ipgui_draw_filled_circle.h"
// #include "ipgui_draw_arc.h"
// #include "ipgui_draw_triangle.h"
// #include "ipgui_draw_builtin_font.h"
// #include "ipgui_gradient_color.h"
// #include "ipgui_screen.h"
// #include "ipgui_input_src_event.h"
// #include "quicksand_medium.h"

// /* 这些符号原本由 spectrum 应用提供，这里给最小定义以便链接整套 IPGUI 源码 */
// ipgui_scr_t main_screen;
// ipgui_image_data_t main_bg_img;
// ipgui_image_data_t power_img;
// ipgui_image_data_t wave_img;
// ipgui_image_data_t tablelamp_img;
// ipgui_image_data_t tablelamp_on_img;
// ipgui_input_src_id_t pointer_id;

// #define SCR_W   800
// #define SCR_H   480

// static u8_t g_fb[SCR_W * SCR_H * 4];

// static ipgui_color_t col(u8_t r, u8_t g, u8_t b, u8_t a)
// {
//     ipgui_color_t c;

//     c.r = r;
//     c.g = g;
//     c.b = b;
//     c.a = a;
//     return c;
// }

// static void wr16(u8_t * p, u16_t v)
// {
//     p[0] = (u8_t)(v);
//     p[1] = (u8_t)(v >> 8);
// }

// static void wr32(u8_t * p, u32_t v)
// {
//     p[0] = (u8_t)(v);
//     p[1] = (u8_t)(v >> 8);
//     p[2] = (u8_t)(v >> 16);
//     p[3] = (u8_t)(v >> 24);
// }

// static int save_bmp(const char * path)
// {
//     int row = (SCR_W * 3 + 3) & ~3;
//     u32_t data_size = (u32_t)row * SCR_H;
//     u32_t file_size = 54 + data_size;
//     u8_t * b = (u8_t *)malloc(file_size);
//     u8_t * p;
//     int x, y, k;

//     if (!b)
//         return 0;

//     memset(b, 0, file_size);
//     b[0] = 'B';
//     b[1] = 'M';
//     wr32(b + 2, file_size);
//     wr32(b + 10, 54);
//     wr32(b + 14, 40);
//     wr32(b + 18, SCR_W);
//     wr32(b + 22, SCR_H);
//     wr16(b + 26, 1);
//     wr16(b + 28, 24);
//     wr32(b + 34, data_size);

//     p = b + 54;
//     for (y = SCR_H - 1; y >= 0; y--) {
//         for (x = 0; x < SCR_W; x++) {
//             u8_t * s = g_fb + ((u32_t)y * SCR_W + x) * 4;

//             *p++ = s[0];   /* B */
//             *p++ = s[1];   /* G */
//             *p++ = s[2];   /* R */
//         }
//         for (k = SCR_W * 3; k < row; k++)
//             *p++ = 0;
//     }

//     {
//         FILE * f = fopen(path, "wb");

//         if (!f) {
//             free(b);
//             return 0;
//         }
//         fwrite(b, 1, file_size, f);
//         fclose(f);
//     }

//     free(b);
//     return 1;
// }

// static void draw_text(ipgui_surf_t * surf,
//                       const ipgui_font_t * font,
//                       const char * text,
//                       ipgui_color_t color,
//                       ipgui_coord_t x, ipgui_coord_t y)
// {
//     ipgui_style_item_t items[4];
//     ipgui_style_t st;
//     ipgui_font_style_t fs;

//     ipgui_style_init(&st, items, 4);
//     ipgui_style_set_text_font(&st, font);
//     ipgui_style_set_text_color(&st, color);
//     ipgui_style_set_text_opacity(&st, 255);

//     ipgui_style_apply_text(&st, &fs);
//     ipgui_draw_builtin_text(surf, (ipgui_aabb_t *)0, &fs,
//                             (const s8_t *)text, x, y);
// }

// static void draw_circle(ipgui_surf_t * surf, ipgui_coord_t cx, ipgui_coord_t cy,
//                         ipgui_coord_t r, ipgui_color_t color)
// {
//     ipgui_style_item_t items[4];
//     ipgui_style_t st;
//     ipgui_filled_circle_style_t cs;

//     ipgui_style_init(&st, items, 4);
//     ipgui_style_set_filled_circle_color(&st, color);
//     ipgui_style_set_filled_circle_opacity(&st, 255);

//     ipgui_style_apply_filled_circle(&st, &cs);
//     ipgui_draw_filled_circle(surf, (ipgui_aabb_t *)0, cx, cy, r, &cs);
// }

// static int check_style_api(void)
// {
//     int fail = 0;
//     ipgui_style_item_t a_items[8];
//     ipgui_style_item_t b_items[8];
//     ipgui_style_t a;
//     ipgui_style_t b;
//     ipgui_style_val_t v;
//     ipgui_box_bg_style_t bg;

//     ipgui_style_init(&a, a_items, 8);
//     ipgui_style_init(&b, b_items, 8);

//     ipgui_style_set_box_bg_color(&a, col(255, 0, 0, 255));
//     ipgui_style_set_box_border_width(&a, 3);

//     if (!ipgui_style_get(&a, IPGUI_BOX_BG_COLOR, &v) || v.color.r != 255 ||
//         v.color.g != 0 || v.color.b != 0) {
//         printf("FAIL: get box bg color\n");
//         fail++;
//     }

//     if (!ipgui_style_get(&a, IPGUI_BOX_BORDER_WIDTH, &v) || v.val1 != 3) {
//         printf("FAIL: get border width\n");
//         fail++;
//     }

//     /* b 先设绿色，再 merge a：绿色保留，只补 border width */
//     ipgui_style_set_box_bg_color(&b, col(0, 255, 0, 255));
//     if (ipgui_style_merge(&b, &a) != IPGUI_ERR_OK) {
//         printf("FAIL: merge\n");
//         fail++;
//     }
//     if (!ipgui_style_get(&b, IPGUI_BOX_BG_COLOR, &v) || v.color.g != 255) {
//         printf("FAIL: merge overwrote dst\n");
//         fail++;
//     }
//     if (!ipgui_style_get(&b, IPGUI_BOX_BORDER_WIDTH, &v) || v.val1 != 3) {
//         printf("FAIL: merge missed src prop\n");
//         fail++;
//     }

//     if (!ipgui_style_remove(&a, IPGUI_BOX_BG_COLOR) ||
//         ipgui_style_has(&a, IPGUI_BOX_BG_COLOR)) {
//         printf("FAIL: remove\n");
//         fail++;
//     }

//     /* 空样式 apply 后应落默认值：不透明度 255、纯色、blend NORMAL */
//     ipgui_style_apply_box_bg(&a, &bg);
//     if (bg.opacity != 255 || bg.blend_mode != IPGUI_BLEND_NORMAL ||
//         bg.paint.type != IPGUI_PAINT_COLOR) {
//         printf("FAIL: apply defaults\n");
//         fail++;
//     }

//     if (fail == 0)
//         printf("PASS: style set/get/merge/remove/apply\n");
//     return fail == 0;
// }

// int main(void)
// {
//     ipgui_surf_t surf;
//     ipgui_aabb_t full;
//     ipgui_aabb_t card_box;
//     ipgui_style_item_t card_items[16];
//     ipgui_style_t card;
//     ipgui_box_style_t bs;
//     ipgui_box_bg_style_t bg;
//     ipgui_box_border_style_t bd;
//     ipgui_box_outer_shadow_style_t sh;
//     int api_ok;

//     if (ipgui_init() != IPGUI_ERR_OK) {
//         printf("ipgui_init failed\n");
//         return 1;
//     }

//     memset(&surf, 0, sizeof(surf));
//     surf.surf.start.x = 0;
//     surf.surf.start.y = 0;
//     surf.surf.end.x   = SCR_W - 1;
//     surf.surf.end.y   = SCR_H - 1;
//     surf.color        = g_fb;
//     surf.stride       = SCR_W * 4;
//     surf.pix_fmt      = PIX_FMT_BGRA8888;
//     surf.pix_size     = 4;

//     full.start.x = 0;
//     full.start.y = 0;
//     full.end.x   = SCR_W - 1;
//     full.end.y   = SCR_H - 1;
//     ipgui_fill_color(&surf, (ipgui_aabb_t *)0, &full,
//                      col(13, 17, 27, 255), 255, IPGUI_BLEND_NORMAL);

//     /* ---------- 卡片：圆角 + 背景 + 边框 + 外阴影，全部来自 style ---------- */
//     ipgui_style_init(&card, card_items, 16);

//     ipgui_style_set_box_left_top_radius(&card, 24);
//     ipgui_style_set_box_right_top_radius(&card, 24);
//     ipgui_style_set_box_left_bottom_radius(&card, 24);
//     ipgui_style_set_box_right_bottom_radius(&card, 24);

//     ipgui_style_set_box_bg_color(&card, col(27, 35, 51, 255));
//     ipgui_style_set_box_bg_opacity(&card, 255);

//     ipgui_style_set_box_border_width(&card, 2);
//     ipgui_style_set_box_border_color(&card, col(46, 58, 82, 255));
//     ipgui_style_set_box_border_opacity(&card, 255);

//     ipgui_style_set_box_shadow_color(&card, col(0, 0, 0, 255));
//     ipgui_style_set_box_shadow_opacity(&card, 120);
//     ipgui_style_set_box_shadow_blur(&card, 26);
//     ipgui_style_set_box_shadow_spread(&card, 0);
//     ipgui_style_set_box_shadow_offset_x(&card, 0);
//     ipgui_style_set_box_shadow_offset_y(&card, 10);

//     card_box.start.x = 48;
//     card_box.start.y = 40;
//     card_box.end.x   = 752;
//     card_box.end.y   = 440;

//     ipgui_style_apply_box_shape(&card, &bs);
//     ipgui_style_apply_box_bg(&card, &bg);
//     ipgui_style_apply_box_border(&card, &bd);
//     ipgui_style_apply_box_shadow(&card, &sh);

//     ipgui_draw_box_outer_shadow(&surf, (ipgui_aabb_t *)0, &card_box, &bs, &sh);
//     ipgui_draw_box_background(&surf, (ipgui_aabb_t *)0, &card_box, &bs, &bg);
//     ipgui_draw_box_border(&surf, (ipgui_aabb_t *)0, &card_box, &bs, &bd);

//     /* ---------- 渐变条：paint type + gradient source ---------- */
//     {
//         ipgui_grad_src_t grad;
//         ipgui_gradient_color_stop_t s0;
//         ipgui_gradient_color_stop_t s1;
//         ipgui_aabb_t bar_box;
//         ipgui_style_item_t items[12];
//         ipgui_style_t st;
//         ipgui_box_style_t bbs;
//         ipgui_box_bg_style_t bbg;

//         memset(&grad, 0, sizeof(grad));
//         grad.grad_type = IPGUI_GRADIENT_TYPE_LINEAR;
//         ipgui_liner_gradient_init(&grad.grad.liner_grad, 0.0f, 0.0f, 1.0f, 0.0f);
//         s0.color = col(79, 91, 232, 255);
//         s0.pos   = 0;
//         s1.color = col(15, 220, 120, 255);
//         s1.pos   = 255;
//         ipgui_liner_gradient_add_stop(&grad.grad.liner_grad, &s0);
//         ipgui_liner_gradient_add_stop(&grad.grad.liner_grad, &s1);

//         bar_box.start.x = 80;
//         bar_box.start.y = 150;
//         bar_box.end.x   = 720;
//         bar_box.end.y   = 192;
//         ipgui_liner_gradient_apply_to_aabb(&grad.grad.liner_grad, &bar_box);

//         ipgui_style_init(&st, items, 12);
//         ipgui_style_set_box_left_top_radius(&st, 12);
//         ipgui_style_set_box_right_top_radius(&st, 12);
//         ipgui_style_set_box_left_bottom_radius(&st, 12);
//         ipgui_style_set_box_right_bottom_radius(&st, 12);
//         ipgui_style_set_box_bg_paint_type(&st, IPGUI_PAINT_GRADIENT);
//         ipgui_style_set_box_bg_grad(&st, &grad);
//         ipgui_style_set_box_bg_opacity(&st, 255);

//         ipgui_style_apply_box_shape(&st, &bbs);
//         ipgui_style_apply_box_bg(&st, &bbg);
//         ipgui_draw_box_background(&surf, (ipgui_aabb_t *)0, &bar_box, &bbs, &bbg);
//     }

//     /* ---------- 标题与副标题 ---------- */
//     draw_text(&surf, &quicksand_medium_28px, "IPGUI STYLE",
//               col(232, 238, 249, 255), 80, 66);
//     draw_text(&surf, &quicksand_medium_16px, "style -> gfx apply -> pixels",
//               col(138, 151, 178, 255), 80, 112);

//     /* ---------- 填充圆 ---------- */
//     draw_circle(&surf, 130, 262, 26, col(248, 113, 113, 255));
//     draw_circle(&surf, 200, 262, 26, col(245, 170, 35, 255));
//     draw_circle(&surf, 270, 262, 26, col(15, 220, 120, 255));

//     /* ---------- 线 ---------- */
//     {
//         ipgui_style_item_t items[8];
//         ipgui_style_t st;
//         ipgui_line_style_t ls;
//         ipgui_line_t line;

//         ipgui_style_init(&st, items, 8);
//         ipgui_style_set_line_width(&st, 8);
//         ipgui_style_set_line_cap(&st, IPGUI_LINE_CAP_ROUND);
//         ipgui_style_set_line_color(&st, col(117, 131, 251, 255));
//         ipgui_style_set_line_opacity(&st, 255);

//         ipgui_style_apply_line(&st, &ls);
//         line.start.x = 350;
//         line.start.y = 262;
//         line.end.x   = 700;
//         line.end.y   = 262;
//         ipgui_draw_line(&surf, (ipgui_aabb_t *)0, &line, &ls);
//     }

//     /* ---------- 三角 ---------- */
//     {
//         ipgui_style_item_t items[4];
//         ipgui_style_t st;
//         ipgui_triangle_style_t ts;
//         ipgui_point_t p1;
//         ipgui_point_t p2;
//         ipgui_point_t p3;

//         ipgui_style_init(&st, items, 4);
//         ipgui_style_set_triangle_color(&st, col(245, 170, 35, 255));
//         ipgui_style_set_triangle_opacity(&st, 255);

//         ipgui_style_apply_triangle(&st, &ts);
//         p1.x = 130; p1.y = 330;
//         p2.x = 210; p2.y = 330;
//         p3.x = 170; p3.y = 398;
//         ipgui_draw_triangle(&surf, (ipgui_aabb_t *)0, &p1, &p2, &p3, &ts);
//     }

//     /* ---------- 圆弧 ---------- */
//     {
//         ipgui_style_item_t items[8];
//         ipgui_style_t st;
//         ipgui_arc_style_t as;
//         ipgui_arc_t arc;

//         ipgui_style_init(&st, items, 8);
//         ipgui_style_set_arc_color(&st, col(79, 91, 232, 255));
//         ipgui_style_set_arc_opacity(&st, 255);
//         ipgui_style_set_arc_sep_type(&st, IPGUI_ARC_ENDPOINT_TYPE_ROUND);
//         ipgui_style_set_arc_eep_type(&st, IPGUI_ARC_ENDPOINT_TYPE_ROUND);

//         ipgui_style_apply_arc(&st, &as);
//         arc.cx    = 610;
//         arc.cy    = 340;
//         arc.er    = 58;
//         arc.ir    = 42;
//         arc.start = 35;
//         arc.dir   = IPGUI_ARC_DRAW_DIR_CW;
//         arc.angle = 285;
//         ipgui_draw_arc(&surf, (ipgui_aabb_t *)0, &arc, &as);
//     }

//     draw_text(&surf, &quicksand_medium_14px,
//               "gradient / filled circle / line / triangle / arc",
//               col(138, 151, 178, 255), 80, 412);

//     api_ok = check_style_api();

//     if (!save_bmp("style_probe.bmp")) {
//         printf("save bmp failed\n");
//         return 1;
//     }

//     printf("saved style_probe.bmp\n");
//     return api_ok ? 0 : 2;
// }
