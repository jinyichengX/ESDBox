/* 图元逐像素等价性测试：同一份确定性形状序列，分别用新旧两版绘图库渲染，
 * 每次只画一个图元，对“形状 bbox（含 clip/出界）”做 FNV-1a 64 哈希。
 * 用法：
 *   pixel_equiv <hash.bin> [N]
 *   pixel_equiv --one <index> <out.ppm>
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

#include "ipgui_core.h"
#include "ipgui_color.h"
#include "ipgui_blend.h"
#include "ipgui_draw_arc.h"
#include "ipgui_draw_line.h"
#include "ipgui_draw_triangle.h"
#include "ipgui_draw_filled_circle.h"
#include "ipgui_draw_box_background.h"
#include "ipgui_box_style.h"
#include "ipgui_draw_polygon.h"

#define W 320
#define H 240
#define N_DEFAULT 1000000

extern ipgui_err_t ipgui_mem_module_init(void);

static uint8_t  g_buf[W * H * 4];
static ipgui_surf_t g_surf;
static uint64_t g_rng;

typedef struct {
    int type;              /* 0 rect, 1 rrect, 2 tri, 3 circle, 4 ring, 5 line, 6 poly */
    int x, y, w, h, r;
    int ax, ay, bx, by, cx, cy;
    int x1, y1, x2, y2, lw, cap;
    int er, ir, start, angle, dir;
    int npts;
    int px[10], py[10];
    ipgui_color_t color;
    int opa;
    int use_clip;
    int clip_x0, clip_y0, clip_x1, clip_y1;
} shape_t;

static uint32_t rnd_u32(void)
{
    g_rng ^= g_rng >> 12;
    g_rng ^= g_rng << 25;
    g_rng ^= g_rng >> 27;
    return (uint32_t)((g_rng * 2685821657736338717ULL) >> 32);
}

static int rr(int lo, int hi)
{
    if (hi <= lo) return lo;
    return lo + (int)(rnd_u32() % (uint32_t)(hi - lo + 1));
}

static void bg_pixel(int x, int y, uint8_t * p)
{
    if (((x / 16) + (y / 16)) & 1) { p[0] = 120; p[1] = 90;  p[2] = 70;  p[3] = 255; }
    else                           { p[0] = 210; p[1] = 200; p[2] = 190; p[3] = 255; }
}

static void make_shape(shape_t * s)
{
    int t = rr(0, 99);
    memset(s, 0, sizeof(*s));

    if (t < 14)      s->type = 0;
    else if (t < 28) s->type = 1;
    else if (t < 48) s->type = 2;
    else if (t < 63) s->type = 3;
    else if (t < 78) s->type = 4;
    else if (t < 90) s->type = 5;
    else             s->type = 6;

    s->color.r = (u8_t)rr(0, 255);
    s->color.g = (u8_t)rr(0, 255);
    s->color.b = (u8_t)rr(0, 255);
    s->color.a = (u8_t)((rr(0, 99) < 70) ? 255 : rr(0, 255));

    {
        int o = rr(0, 99);
        if (o < 40)      s->opa = 255;
        else if (o < 55) s->opa = 128;
        else if (o < 70) s->opa = 100;
        else if (o < 85) s->opa = 64;
        else if (o < 97) s->opa = rr(1, 254);
        else             s->opa = (o == 97) ? 0 : (o == 98 ? 1 : 3);
    }

    s->use_clip = (rr(0, 99) < 20);
    if (s->use_clip) {
        s->clip_x0 = rr(-40, W - 20);
        s->clip_y0 = rr(-40, H - 20);
        s->clip_x1 = s->clip_x0 + rr(0, W + 40);
        s->clip_y1 = s->clip_y0 + rr(0, H + 40);
    }

    switch (s->type) {
    case 0:
    case 1:
        s->w = rr(1, W + 120);
        s->h = rr(1, H + 120);
        s->x = rr(-100, W + 80);
        s->y = rr(-100, H + 80);
        if (s->type == 1) {
            int m = (s->w < s->h ? s->w : s->h) / 2;
            s->r = rr(0, m + 12);
        }
        break;
    case 2:
        s->ax = rr(-110, W + 110); s->ay = rr(-110, H + 110);
        s->bx = rr(-110, W + 110); s->by = rr(-110, H + 110);
        s->cx = rr(-110, W + 110); s->cy = rr(-110, H + 110);
        /* 避免完全重复顶点；偶尔制造水平边 */
        if (s->ax == s->bx && s->ay == s->by) s->bx += 7;
        if (s->ax == s->cx && s->ay == s->cy) s->cx += 5;
        if (s->bx == s->cx && s->by == s->cy) s->cx += 5;
        /* 避开水平边（dy=0）和零面积，旧光栅器会除零 */
        if (s->ay == s->by) s->by += 1;
        if (s->ay == s->cy) s->cy += 1;
        if (s->by == s->cy) s->cy += 1;
        if ((s->bx - s->ax) * (s->cy - s->ay) -
            (s->by - s->ay) * (s->cx - s->ax) == 0)
            s->cx += 3;
        break;
    case 3:
        s->cx = rr(-100, W + 100);
        s->cy = rr(-100, H + 100);
        s->r  = rr(1, 150);
        break;
    case 4:
        s->cx = rr(-100, W + 100);
        s->cy = rr(-100, H + 100);
        s->er = rr(1, 150);
        s->ir = rr(0, s->er - 1);
        s->start = rr(0, 359);
        s->angle = (rr(0, 99) < 30) ? 360 : rr(1, 360);
        s->dir = rr(0, 1);
        break;
    case 5:
        s->x1 = rr(-120, W + 120); s->y1 = rr(-120, H + 120);
        s->x2 = rr(-120, W + 120); s->y2 = rr(-120, H + 120);
        if (s->x1 == s->x2 && s->y1 == s->y2) s->x2 += 9;
        s->lw = rr(1, 32);
        s->cap = rr(0, 1);
        break;
    default: {
        int i;
        s->npts = rr(3, 8);
        for (i = 0; i < s->npts; i++) {
            s->px[i] = rr(-110, W + 110);
            s->py[i] = rr(-110, H + 110);
            if (i > 0 && s->px[i] == s->px[i - 1] && s->py[i] == s->py[i - 1])
                s->px[i] += 3;
        }
        /* 避开水平边；旧光栅器遇到 dy=0 会除零 */
        for (i = 0; i < 2; i++) {
            int k;
            for (k = 0; k < s->npts; k++) {
                int j = (k + 1) % s->npts;
                if (s->py[k] == s->py[j]) s->py[j] += 1;
            }
        }
        break;
    }
    }
}

static int bbox_of(const shape_t * s, int * x0, int * y0, int * x1, int * y1)
{
    int m = 3;
    int a, b, c, d;

    switch (s->type) {
    case 0:
    case 1:
        a = s->x - s->r - m; b = s->y - s->r - m;
        c = s->x + s->w + s->r + m; d = s->y + s->h + s->r + m;
        break;
    case 2:
        a = (s->ax < s->bx ? s->ax : s->bx); a = (a < s->cx ? a : s->cx);
        b = (s->ay < s->by ? s->ay : s->by); b = (b < s->cy ? b : s->cy);
        c = (s->ax > s->bx ? s->ax : s->bx); c = (c > s->cx ? c : s->cx);
        d = (s->ay > s->by ? s->ay : s->by); d = (d > s->cy ? d : s->cy);
        a -= m; b -= m; c += m; d += m;
        break;
    case 3:
        a = s->cx - s->r - m; b = s->cy - s->r - m;
        c = s->cx + s->r + m; d = s->cy + s->r + m;
        break;
    case 4:
        a = s->cx - s->er - m; b = s->cy - s->er - m;
        c = s->cx + s->er + m; d = s->cy + s->er + m;
        break;
    case 5: {
        int hw = s->lw / 2 + m;
        a = (s->x1 < s->x2 ? s->x1 : s->x2) - hw;
        b = (s->y1 < s->y2 ? s->y1 : s->y2) - hw;
        c = (s->x1 > s->x2 ? s->x1 : s->x2) + hw;
        d = (s->y1 > s->y2 ? s->y1 : s->y2) + hw;
        break;
    }
    default: {
        int i;
        a = s->px[0]; b = s->py[0]; c = s->px[0]; d = s->py[0];
        for (i = 1; i < s->npts; i++) {
            if (s->px[i] < a) a = s->px[i];
            if (s->py[i] < b) b = s->py[i];
            if (s->px[i] > c) c = s->px[i];
            if (s->py[i] > d) d = s->py[i];
        }
        a -= m; b -= m; c += m; d += m;
        break;
    }
    }

    if (a < 0) a = 0;
    if (b < 0) b = 0;
    if (c > W - 1) c = W - 1;
    if (d > H - 1) d = H - 1;
    if (a > c || b > d) return 0;

    *x0 = a; *y0 = b; *x1 = c; *y1 = d;
    return 1;
}

static void reset_box(int x0, int y0, int x1, int y1)
{
    int x, y;
    for (y = y0; y <= y1; y++) {
        uint8_t * row = g_buf + ((size_t)y * W + x0) * 4;
        for (x = x0; x <= x1; x++) {
            bg_pixel(x, y, row);
            row += 4;
        }
    }
}

static void draw_shape(const shape_t * s)
{
    ipgui_aabb_t clip, clip_tmp;
    ipgui_aabb_t * pclip = NULL;

    if (s->use_clip) {
        clip.start.x = s->clip_x0; clip.start.y = s->clip_y0;
        clip.end.x = s->clip_x1;   clip.end.y = s->clip_y1;
        pclip = &clip_tmp;
        *pclip = clip;
    }

    switch (s->type) {
    case 0:
    case 1: {
        ipgui_aabb_t box;
        ipgui_box_style_t bs;
        ipgui_box_bg_style_t bg;
        box.start.x = s->x; box.start.y = s->y;
        box.end.x = s->x + s->w - 1; box.end.y = s->y + s->h - 1;
        memset(&bs, 0, sizeof(bs));
        if (s->type == 1) {
            bs.left_top_radius = bs.right_top_radius = (ipgui_coord_t)s->r;
            bs.left_bottom_radius = bs.right_bottom_radius = (ipgui_coord_t)s->r;
        }
        memset(&bg, 0, sizeof(bg));
        bg.paint.type = IPGUI_PAINT_COLOR;
        bg.paint.src.color = s->color;
        bg.opacity = (u8_t)s->opa;
        bg.blend_mode = IPGUI_BLEND_NORMAL;
        ipgui_draw_box_background(&g_surf, pclip, &box, &bs, &bg);
        break;
    }
    case 2: {
        ipgui_point_t p1, p2, p3;
        ipgui_triangle_style_t st;
        p1.x = s->ax; p1.y = s->ay;
        p2.x = s->bx; p2.y = s->by;
        p3.x = s->cx; p3.y = s->cy;
        memset(&st, 0, sizeof(st));
        st.paint.type = IPGUI_PAINT_COLOR; st.paint.src.color = s->color;
        st.opacity = (u8_t)s->opa; st.blend_mode = IPGUI_BLEND_NORMAL;
        ipgui_draw_triangle(&g_surf, pclip, &p1, &p2, &p3, &st);
        break;
    }
    case 3: {
        ipgui_filled_circle_style_t st;
        memset(&st, 0, sizeof(st));
        st.paint.type = IPGUI_PAINT_COLOR; st.paint.src.color = s->color;
        st.opacity = (u8_t)s->opa; st.blend_mode = IPGUI_BLEND_NORMAL;
        ipgui_draw_filled_circle(&g_surf, pclip, s->cx, s->cy, s->r, &st);
        break;
    }
    case 4: {
        ipgui_arc_t arc;
        ipgui_arc_style_t st;
        arc.cx = s->cx; arc.cy = s->cy;
        arc.er = s->er; arc.ir = s->ir;
        arc.start = s->start; arc.angle = (u16_t)s->angle;
        arc.dir = (ipgui_arc_draw_dir_t)s->dir;
        memset(&st, 0, sizeof(st));
        st.paint.type = IPGUI_PAINT_COLOR; st.paint.src.color = s->color;
        st.opacity = (u8_t)s->opa; st.blend_mode = IPGUI_BLEND_NORMAL;
        st.sep_type = IPGUI_ARC_ENDPOINT_TYPE_BUTT;
        st.eep_type = IPGUI_ARC_ENDPOINT_TYPE_BUTT;
        ipgui_draw_arc(&g_surf, pclip, &arc, &st);
        break;
    }
    case 5: {
        ipgui_line_t line;
        ipgui_line_style_t st;
        line.start.x = s->x1; line.start.y = s->y1;
        line.end.x = s->x2;   line.end.y = s->y2;
        memset(&st, 0, sizeof(st));
        st.width = s->lw;
        st.cap = (ipgui_line_cap_t)s->cap;
        st.paint.type = IPGUI_PAINT_COLOR; st.paint.src.color = s->color;
        st.opacity = (u8_t)s->opa; st.blend_mode = IPGUI_BLEND_NORMAL;
        ipgui_draw_line(&g_surf, pclip, &line, &st);
        break;
    }
    default: {
        ipgui_point_t p[10];
        ipgui_polygon_style_t st;
        int i;
        for (i = 0; i < s->npts; i++) {
            p[i].x = s->px[i];
            p[i].y = s->py[i];
        }
        memset(&st, 0, sizeof(st));
        st.color = s->color;
        st.alpha = (u8_t)s->opa;
        st.blend_mode = IPGUI_BLEND_NORMAL;
        ipgui_draw_polygon(&g_surf, pclip, p, s->npts, &g_ras, &st);
        break;
    }
    }
}

static uint64_t fnv1a(const uint8_t * p, size_t n, uint64_t h)
{
    size_t i;
    for (i = 0; i < n; i++) {
        h ^= p[i];
        h *= 1099511628211ULL;
    }
    return h;
}

static uint64_t hash_box(int x0, int y0, int x1, int y1)
{
    uint64_t h = 1469598103934665603ULL;
    int y;
    for (y = y0; y <= y1; y++) {
        const uint8_t * row = g_buf + ((size_t)y * W + x0) * 4;
        h = fnv1a(row, (size_t)(x1 - x0 + 1) * 4, h);
    }
    return h;
}

static void setup(void)
{
    memset(&g_surf, 0, sizeof(g_surf));
    g_surf.surf.start.x = 0; g_surf.surf.start.y = 0;
    g_surf.surf.end.x = W - 1; g_surf.surf.end.y = H - 1;
    g_surf.color = g_buf;
    g_surf.stride = W * 4;
    g_surf.pix_fmt = PIX_FMT_BGRA8888;
    g_surf.pix_size = 4;
}

static void write_ppm(const char * path)
{
    FILE * f = fopen(path, "wb");
    int x, y;
    if (!f) return;
    fprintf(f, "P6\n%d %d\n255\n", W, H);
    for (y = 0; y < H; y++) {
        for (x = 0; x < W; x++) {
            const uint8_t * p = g_buf + ((size_t)y * W + x) * 4;
            fputc(p[2], f); fputc(p[1], f); fputc(p[0], f);
        }
    }
    fclose(f);
}

int main(int argc, char ** argv)
{
    int i;
    long n = N_DEFAULT;

    if (ipgui_mem_module_init() != IPGUI_ERR_OK) { printf("mem init failed\n"); return 1; }
    if (ipgui_polygon_ras_init(&g_ras) != IPGUI_ERR_OK) { printf("poly init failed\n"); return 1; }
    setup();
    g_rng = 0x9E3779B97F4A7C15ULL;

    if (argc >= 4 && strcmp(argv[1], "--one") == 0) {
        long idx = atol(argv[2]);
        shape_t s;
        for (i = 0; i <= idx; i++) make_shape(&s);
        printf("index=%ld type=%d opa=%d color=(%u,%u,%u,%u) clip=%d\n",
               idx, s.type, s.opa, s.color.r, s.color.g, s.color.b, s.color.a, s.use_clip);
        if (s.type == 2)
            printf("tri (%d,%d) (%d,%d) (%d,%d)\n", s.ax, s.ay, s.bx, s.by, s.cx, s.cy);
        if (s.type == 6) {
            int k;
            printf("poly n=%d", s.npts);
            for (k = 0; k < s.npts; k++) printf(" (%d,%d)", s.px[k], s.py[k]);
            printf("\n");
        }
        fflush(stdout);
        for (i = 0; i < H; i++) {
            int x;
            for (x = 0; x < W; x++) bg_pixel(x, i, g_buf + ((size_t)i * W + x) * 4);
        }
        draw_shape(&s);
        write_ppm(argv[3]);
        return 0;
    }

    if (argc >= 3) n = atol(argv[2]);
    if (argc < 2) { printf("usage: %s <hash.bin> [N]\n", argv[0]); return 1; }

    {
        FILE * f = fopen(argv[1], "wb");
        uint64_t digest = 1469598103934665603ULL;
        int printed = 0;
        if (!f) { printf("open %s failed\n", argv[1]); return 1; }
        setvbuf(f, NULL, _IONBF, 0);

        for (i = 0; i < n; i++) {
            shape_t s;
            uint64_t h;
            int x0, y0, x1, y1;

            make_shape(&s);
            if (!bbox_of(&s, &x0, &y0, &x1, &y1)) {
                h = 0;
            } else {
                reset_box(x0, y0, x1, y1);
                draw_shape(&s);
                h = hash_box(x0, y0, x1, y1);
            }
            fwrite(&h, sizeof(h), 1, f);
            digest ^= h;
            digest *= 1099511628211ULL;
            if (printed < 8) { printf("%d,%016llx\n", i, (unsigned long long)h); printed++; }
        }
        fclose(f);
        printf("n=%ld digest=%016llx\n", n, (unsigned long long)digest);
    }
    return 0;
}
