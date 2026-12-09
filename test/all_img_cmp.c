/* 全图元对比：当前 gfx vs LVGL 8.3.11
 * opa255：并排图（左 gfx / 右 LVGL）+ 像素差异统计 + 计时 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <windows.h>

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

#include "lvgl.h"
#include "draw/sw/lv_draw_sw.h"
#include "core/lv_refr.h"
#include "lodepng.h"

#define W 800
#define H 480

extern ipgui_err_t ipgui_mem_module_init(void);

enum { SH_RECT, SH_RRECT, SH_TRI, SH_CIRCLE, SH_RING, SH_LINE, SH_POLY };

typedef struct {
    const char * name;
    int type;
    int x, y, w, h, r;
    int ax, ay, bx, by, cx, cy;
    int x1, y1, x2, y2, width, cap;
    int pts[12];
    int npts;
} shape_t;

static uint8_t g_bg[W * H * 4];
static uint8_t g_gfx[W * H * 4];
static uint8_t g_lv[W * H * 4];
static uint8_t g_out[(W * 2 + 4) * H * 4];
static ipgui_surf_t g_surf;
static ipgui_color_t g_color;
static lv_draw_sw_ctx_t g_ctx;
static lv_area_t g_area;
static lv_disp_draw_buf_t g_draw_buf;
static lv_disp_drv_t g_disp_drv;
static LARGE_INTEGER g_freq;

static void flush_cb(lv_disp_drv_t * drv, const lv_area_t * area, lv_color_t * color_p)
{
    (void)drv; (void)area; (void)color_p;
}

static void bg_init(void)
{
    int x, y;
    for (y = 0; y < H; y++) for (x = 0; x < W; x++) {
        uint8_t * p = g_bg + ((size_t)y * W + x) * 4;
        if (((x / 40) + (y / 40)) & 1) { p[0]=120; p[1]=90;  p[2]=70;  p[3]=255; }
        else                           { p[0]=210; p[1]=200; p[2]=190; p[3]=255; }
    }
}

static void gfx_rect(int x, int y, int w, int h, int r, int opa)
{
    ipgui_aabb_t box; ipgui_box_style_t bs; ipgui_box_bg_style_t bg;
    box.start.x = x; box.start.y = y; box.end.x = x + w - 1; box.end.y = y + h - 1;
    memset(&bs, 0, sizeof(bs));
    bs.left_top_radius = bs.right_top_radius = r;
    bs.left_bottom_radius = bs.right_bottom_radius = r;
    memset(&bg, 0, sizeof(bg));
    bg.paint.type = IPGUI_PAINT_COLOR;
    bg.paint.src.color = g_color;
    bg.opacity = (u8_t)opa;
    bg.blend_mode = IPGUI_BLEND_NORMAL;
    ipgui_draw_box_background(&g_surf, (ipgui_aabb_t *)0, &box, &bs, &bg);
}

static void gfx_tri(int x1,int y1,int x2,int y2,int x3,int y3,int opa)
{
    ipgui_point_t p1,p2,p3; ipgui_triangle_style_t st;
    p1.x=x1;p1.y=y1;p2.x=x2;p2.y=y2;p3.x=x3;p3.y=y3;
    memset(&st,0,sizeof(st));
    st.paint.type=IPGUI_PAINT_COLOR; st.paint.src.color=g_color;
    st.opacity=(u8_t)opa; st.blend_mode=IPGUI_BLEND_NORMAL;
    ipgui_draw_triangle(&g_surf,(ipgui_aabb_t*)0,&p1,&p2,&p3,&st);
}

static void gfx_circle(int cx,int cy,int r,int opa)
{
    ipgui_filled_circle_style_t st;
    memset(&st,0,sizeof(st));
    st.paint.type=IPGUI_PAINT_COLOR; st.paint.src.color=g_color;
    st.opacity=(u8_t)opa; st.blend_mode=IPGUI_BLEND_NORMAL;
    ipgui_draw_filled_circle(&g_surf,(ipgui_aabb_t*)0,cx,cy,r,&st);
}

static void gfx_ring(int cx,int cy,int er,int ir,int opa)
{
    ipgui_arc_t arc; ipgui_arc_style_t st;
    arc.cx=cx; arc.cy=cy; arc.er=er; arc.ir=ir;
    arc.start=0; arc.angle=360; arc.dir=IPGUI_ARC_DRAW_DIR_CW;
    memset(&st,0,sizeof(st));
    st.paint.type=IPGUI_PAINT_COLOR; st.paint.src.color=g_color;
    st.opacity=(u8_t)opa; st.blend_mode=IPGUI_BLEND_NORMAL;
    st.sep_type=IPGUI_ARC_ENDPOINT_TYPE_BUTT; st.eep_type=IPGUI_ARC_ENDPOINT_TYPE_BUTT;
    ipgui_draw_arc(&g_surf,(ipgui_aabb_t*)0,&arc,&st);
}

static void gfx_line(int x1,int y1,int x2,int y2,int w,int cap,int opa)
{
    ipgui_line_t line; ipgui_line_style_t st;
    line.start.x=x1; line.start.y=y1; line.end.x=x2; line.end.y=y2;
    memset(&st,0,sizeof(st));
    st.width=w; st.cap=(ipgui_line_cap_t)cap;
    st.paint.type=IPGUI_PAINT_COLOR; st.paint.src.color=g_color;
    st.opacity=(u8_t)opa; st.blend_mode=IPGUI_BLEND_NORMAL;
    ipgui_draw_line(&g_surf,(ipgui_aabb_t*)0,&line,&st);
}

static void gfx_poly(const shape_t * s,int opa)
{
    ipgui_point_t p[12]; ipgui_polygon_style_t st; int i;
    for (i=0;i<s->npts;i++){p[i].x=s->pts[i*2];p[i].y=s->pts[i*2+1];}
    memset(&st,0,sizeof(st));
    st.color=g_color; st.alpha=(u8_t)opa; st.blend_mode=IPGUI_BLEND_NORMAL;
    ipgui_draw_polygon(&g_surf,(ipgui_aabb_t*)0,p,s->npts,&g_ras,&st);
}

static void lv_rect(int x,int y,int w,int h,int r,int opa)
{
    lv_draw_rect_dsc_t dsc; lv_area_t area;
    lv_draw_rect_dsc_init(&dsc);
    dsc.bg_color=lv_color_hex(0xFF4020); dsc.bg_opa=(lv_opa_t)opa;
    dsc.radius=(lv_coord_t)r; dsc.blend_mode=LV_BLEND_MODE_NORMAL;
    area.x1=x;area.y1=y;area.x2=x+w-1;area.y2=y+h-1;
    lv_draw_rect((lv_draw_ctx_t*)&g_ctx,&dsc,&area);
}

static void lv_tri(int x1,int y1,int x2,int y2,int x3,int y3,int opa)
{
    lv_draw_rect_dsc_t dsc; lv_point_t p[3];
    lv_draw_rect_dsc_init(&dsc);
    dsc.bg_color=lv_color_hex(0xFF4020); dsc.bg_opa=(lv_opa_t)opa;
    dsc.radius=0; dsc.blend_mode=LV_BLEND_MODE_NORMAL;
    p[0].x=(lv_coord_t)x1;p[0].y=(lv_coord_t)y1;
    p[1].x=(lv_coord_t)x2;p[1].y=(lv_coord_t)y2;
    p[2].x=(lv_coord_t)x3;p[2].y=(lv_coord_t)y3;
    lv_draw_triangle((lv_draw_ctx_t*)&g_ctx,&dsc,p);
}

static void lv_circle(int cx,int cy,int r,int opa)
{
    lv_draw_rect_dsc_t dsc; lv_area_t area;
    lv_draw_rect_dsc_init(&dsc);
    dsc.bg_color=lv_color_hex(0xFF4020); dsc.bg_opa=(lv_opa_t)opa;
    dsc.radius=LV_RADIUS_CIRCLE; dsc.blend_mode=LV_BLEND_MODE_NORMAL;
    area.x1=cx-r;area.y1=cy-r;area.x2=cx+r-1;area.y2=cy+r-1;
    lv_draw_rect((lv_draw_ctx_t*)&g_ctx,&dsc,&area);
}

static void lv_ring(int cx,int cy,int er,int ir,int opa)
{
    lv_draw_arc_dsc_t dsc; lv_point_t c;
    lv_draw_arc_dsc_init(&dsc);
    dsc.color=lv_color_hex(0xFF4020); dsc.opa=(lv_opa_t)opa;
    dsc.width=(lv_coord_t)(er-ir); dsc.rounded=0; dsc.blend_mode=LV_BLEND_MODE_NORMAL;
    c.x=(lv_coord_t)cx;c.y=(lv_coord_t)cy;
    lv_draw_arc((lv_draw_ctx_t*)&g_ctx,&dsc,&c,(uint16_t)er,0,360);
}

static void lv_line(int x1,int y1,int x2,int y2,int w,int cap,int opa)
{
    lv_draw_line_dsc_t dsc; lv_point_t p1,p2;
    lv_draw_line_dsc_init(&dsc);
    dsc.color=lv_color_hex(0xFF4020); dsc.opa=(lv_opa_t)opa;
    dsc.width=(uint16_t)w;
    dsc.round_start=(cap!=0)?1:0; dsc.round_end=(cap!=0)?1:0;
    dsc.blend_mode=LV_BLEND_MODE_NORMAL;
    p1.x=(lv_coord_t)x1;p1.y=(lv_coord_t)y1;
    p2.x=(lv_coord_t)x2;p2.y=(lv_coord_t)y2;
    lv_draw_line((lv_draw_ctx_t*)&g_ctx,&dsc,&p1,&p2);
}

static void lv_poly(const shape_t * s,int opa)
{
    lv_draw_rect_dsc_t dsc; lv_point_t p[12]; int i;
    lv_draw_rect_dsc_init(&dsc);
    dsc.bg_color=lv_color_hex(0xFF4020); dsc.bg_opa=(lv_opa_t)opa;
    dsc.radius=0; dsc.blend_mode=LV_BLEND_MODE_NORMAL;
    for (i=0;i<s->npts;i++){p[i].x=(lv_coord_t)s->pts[i*2];p[i].y=(lv_coord_t)s->pts[i*2+1];}
    lv_draw_polygon((lv_draw_ctx_t*)&g_ctx,&dsc,p,(uint16_t)s->npts);
}

static void draw_gfx(const shape_t * s,int opa)
{
    switch(s->type){
    case SH_RECT: gfx_rect(s->x,s->y,s->w,s->h,0,opa); break;
    case SH_RRECT:gfx_rect(s->x,s->y,s->w,s->h,s->r,opa); break;
    case SH_TRI:  gfx_tri(s->ax,s->ay,s->bx,s->by,s->cx,s->cy,opa); break;
    case SH_CIRCLE:gfx_circle(s->ax,s->ay,s->r,opa); break;
    case SH_RING: gfx_ring(s->ax,s->ay,s->w,s->h,opa); break;
    case SH_LINE: gfx_line(s->x1,s->y1,s->x2,s->y2,s->width,s->cap,opa); break;
    case SH_POLY: gfx_poly(s,opa); break;
    }
}

static void draw_lv(const shape_t * s,int opa)
{
    switch(s->type){
    case SH_RECT: lv_rect(s->x,s->y,s->w,s->h,0,opa); break;
    case SH_RRECT:lv_rect(s->x,s->y,s->w,s->h,s->r,opa); break;
    case SH_TRI:  lv_tri(s->ax,s->ay,s->bx,s->by,s->cx,s->cy,opa); break;
    case SH_CIRCLE:lv_circle(s->ax,s->ay,s->r,opa); break;
    case SH_RING: lv_ring(s->ax,s->ay,s->w,s->h,opa); break;
    case SH_LINE: lv_line(s->x1,s->y1,s->x2,s->y2,s->width,s->cap,opa); break;
    case SH_POLY: lv_poly(s,opa); break;
    }
}

static double bench(const shape_t * s,int opa,int is_gfx,int iters)
{
    LARGE_INTEGER t0,t1; int i;
    for(i=0;i<20;i++){ if(is_gfx) draw_gfx(s,opa); else draw_lv(s,opa); }
    QueryPerformanceCounter(&t0);
    for(i=0;i<iters;i++){ if(is_gfx) draw_gfx(s,opa); else draw_lv(s,opa); }
    QueryPerformanceCounter(&t1);
    return (double)(t1.QuadPart-t0.QuadPart)*1000000.0/g_freq.QuadPart/iters;
}

/* 左 gfx、右 LVGL，中间 4px 黑色分隔 */
static void composite_and_save(const char * path)
{
    int x, y;
    for (y = 0; y < H; y++) {
        for (x = 0; x < W; x++) {
            const uint8_t * sg = g_gfx + ((size_t)y * W + x) * 4;
            uint8_t * d = g_out + ((size_t)y * (W * 2 + 4) + x) * 4;
            d[0] = sg[2]; d[1] = sg[1]; d[2] = sg[0]; d[3] = 255;

            if (x < 4) {
                uint8_t * dv = g_out + ((size_t)y * (W * 2 + 4) + W + x) * 4;
                dv[0] = dv[1] = dv[2] = 0; dv[3] = 255;
            }

            {
                const uint8_t * sl = g_lv + ((size_t)y * W + x) * 4;
                uint8_t * dl = g_out + ((size_t)y * (W * 2 + 4) + W + 4 + x) * 4;
                dl[0] = sl[2]; dl[1] = sl[1]; dl[2] = sl[0]; dl[3] = 255;
            }
        }
    }

    {
        unsigned char * png = NULL;
        size_t pngsize = 0;
        unsigned err = lodepng_encode_memory(
            &png, &pngsize, g_out, W * 2 + 4, H, LCT_RGBA, 8);
        if (!err && png) {
            FILE * f = fopen(path, "wb");
            if (f) { fwrite(png, 1, pngsize, f); fclose(f); }
        }
        if (png) lv_mem_free(png);
    }
}

/* 逐像素比较 BGRA8888；忽略 alpha 均为 255 的情况 */
static void diff_stats(const uint8_t * a, const uint8_t * b,
                       long * n_diff, long * n_big, int * max_diff, double * mean_diff)
{
    long nd = 0, nb = 0;
    long long sum = 0;
    int mx = 0;
    int x, y, c;
    for (y = 0; y < H; y++) {
        for (x = 0; x < W; x++) {
            const uint8_t * pa = a + ((size_t)y * W + x) * 4;
            const uint8_t * pb = b + ((size_t)y * W + x) * 4;
            int pmax = 0;
            for (c = 0; c < 3; c++) {
                int d = (int)pa[c] - (int)pb[c];
                if (d < 0) d = -d;
                sum += d;
                if (d > pmax) pmax = d;
            }
            if (pmax > 0) nd++;
            if (pmax > 2) nb++;
            if (pmax > mx) mx = pmax;
        }
    }
    *n_diff = nd;
    *n_big = nb;
    *max_diff = mx;
    *mean_diff = (double)sum / ((double)W * H * 3.0);
}

int main(void)
{
    static const shape_t shapes[] = {
        { "rect_1x1", SH_RECT, .x=400,.y=240,.w=1,.h=1 },
        { "rect_3x7", SH_RECT, .x=200,.y=300,.w=3,.h=7 },
        { "rect_16x16", SH_RECT, .x=100,.y=100,.w=16,.h=16 },
        { "rect_32x32", SH_RECT, .x=250,.y=180,.w=32,.h=32 },
        { "rect_64x64", SH_RECT, .x=500,.y=300,.w=64,.h=64 },
        { "rect_200x100", SH_RECT, .x=300,.y=200,.w=200,.h=100 },
        { "rect_400x300", SH_RECT, .x=300,.y=150,.w=400,.h=300 },
        { "rrect_64x64_r4", SH_RRECT, .x=100,.y=100,.w=64,.h=64,.r=4 },
        { "rrect_64x64_r8", SH_RRECT, .x=100,.y=100,.w=64,.h=64,.r=8 },
        { "rrect_100x50_r12", SH_RRECT, .x=200,.y=300,.w=100,.h=50,.r=12 },
        { "rrect_200x100_r16", SH_RRECT, .x=300,.y=200,.w=200,.h=100,.r=16 },
        { "rrect_200x100_r24", SH_RRECT, .x=300,.y=200,.w=200,.h=100,.r=24 },
        { "rrect_300x200_r32", SH_RRECT, .x=250,.y=140,.w=300,.h=200,.r=32 },
        { "rrect_300x200_r64", SH_RRECT, .x=250,.y=140,.w=300,.h=200,.r=64 },
        { "rrect_400x200_r80", SH_RRECT, .x=200,.y=140,.w=400,.h=200,.r=80 },
        { "rrect_120x120_r60", SH_RRECT, .x=340,.y=180,.w=120,.h=120,.r=60 },
        { "tri_400_80", SH_TRI, .ax=400,.ay=80,.bx=560,.by=160,.cx=240,.cy=160 },
        { "tri_400_80b", SH_TRI, .ax=400,.ay=80,.bx=560,.by=320,.cx=240,.cy=320 },
        { "tri_200_100", SH_TRI, .ax=200,.ay=100,.bx=600,.by=100,.cx=400,.cy=400 },
        { "tri_100_380", SH_TRI, .ax=100,.ay=380,.bx=300,.by=100,.cx=500,.cy=380 },
        { "tri_600_80", SH_TRI, .ax=600,.ay=80,.bx=700,.by=380,.cx=500,.cy=380 },
        { "tri_150_150", SH_TRI, .ax=150,.ay=150,.bx=650,.by=150,.cx=400,.cy=420 },
        { "tri_250_60", SH_TRI, .ax=250,.ay=60,.bx=550,.by=420,.cx=250,.cy=420 },
        { "circle_r1", SH_CIRCLE, .ax=400,.ay=240,.r=1 },
        { "circle_r2", SH_CIRCLE, .ax=400,.ay=240,.r=2 },
        { "circle_r4", SH_CIRCLE, .ax=400,.ay=240,.r=4 },
        { "circle_r8", SH_CIRCLE, .ax=400,.ay=240,.r=8 },
        { "circle_r16", SH_CIRCLE, .ax=200,.ay=200,.r=16 },
        { "circle_r32", SH_CIRCLE, .ax=600,.ay=300,.r=32 },
        { "circle_r48", SH_CIRCLE, .ax=400,.ay=240,.r=48 },
        { "circle_r64", SH_CIRCLE, .ax=400,.ay=240,.r=64 },
        { "circle_r100", SH_CIRCLE, .ax=400,.ay=240,.r=100 },
        { "ring_64_56", SH_RING, .ax=400,.ay=240,.w=64,.h=56 },
        { "ring_64_48", SH_RING, .ax=400,.ay=240,.w=64,.h=48 },
        { "ring_64_32", SH_RING, .ax=400,.ay=240,.w=64,.h=32 },
        { "ring_100_90", SH_RING, .ax=400,.ay=240,.w=100,.h=90 },
        { "ring_100_70", SH_RING, .ax=400,.ay=240,.w=100,.h=70 },
        { "ring_32_24", SH_RING, .ax=400,.ay=240,.w=32,.h=24 },
        { "ring_150_140", SH_RING, .ax=400,.ay=240,.w=150,.h=140 },
        { "line_1px_h", SH_LINE, .x1=100,.y1=240,.x2=700,.y2=240,.width=1,.cap=0 },
        { "line_1px_v", SH_LINE, .x1=400,.y1=40,.x2=400,.y2=440,.width=1,.cap=0 },
        { "line_1px_diag", SH_LINE, .x1=100,.y1=100,.x2=700,.y2=400,.width=1,.cap=0 },
        { "line_w2_diag", SH_LINE, .x1=100,.y1=100,.x2=700,.y2=400,.width=2,.cap=0 },
        { "line_w8_diag", SH_LINE, .x1=100,.y1=100,.x2=700,.y2=400,.width=8,.cap=0 },
        { "line_w32_diag", SH_LINE, .x1=100,.y1=100,.x2=700,.y2=400,.width=32,.cap=0 },
        { "line_w8_h", SH_LINE, .x1=100,.y1=240,.x2=700,.y2=240,.width=8,.cap=0 },
        { "line_w8_v", SH_LINE, .x1=400,.y1=40,.x2=400,.y2=440,.width=8,.cap=0 },
        { "line_w16_round", SH_LINE, .x1=100,.y1=100,.x2=700,.y2=400,.width=16,.cap=1 },
        { "poly_diamond", SH_POLY, .npts=4, .pts={400,60,600,200,400,420,200,200} },
        { "poly_hexagon", SH_POLY, .npts=6, .pts={400,60,570,150,570,330,400,420,230,330,230,150} },
    };
    const int n=(int)(sizeof(shapes)/sizeof(shapes[0]));
    int i;
    lv_disp_t * disp;

    QueryPerformanceFrequency(&g_freq);
    if (ipgui_mem_module_init()!=IPGUI_ERR_OK){printf("mem init failed\n");return 1;}
    if (ipgui_polygon_ras_init(&g_ras)!=IPGUI_ERR_OK){printf("poly init failed\n");return 1;}

    memset(&g_surf,0,sizeof(g_surf));
    g_surf.surf.start.x=0; g_surf.surf.start.y=0;
    g_surf.surf.end.x=W-1; g_surf.surf.end.y=H-1;
    g_surf.color=g_gfx; g_surf.stride=W*4;
    g_surf.pix_fmt=PIX_FMT_BGRA8888; g_surf.pix_size=4;
    g_color.r=0xFF;g_color.g=0x40;g_color.b=0x20;g_color.a=0xFF;

    lv_init();
    lv_disp_draw_buf_init(&g_draw_buf,(lv_color_t*)g_lv,NULL,W*H);
    lv_disp_drv_init(&g_disp_drv);
    g_disp_drv.hor_res=W; g_disp_drv.ver_res=H;
    g_disp_drv.draw_buf=&g_draw_buf; g_disp_drv.flush_cb=flush_cb;
    disp=lv_disp_drv_register(&g_disp_drv);
    _lv_refr_set_disp_refreshing(disp);

    memset(&g_ctx,0,sizeof(g_ctx));
    lv_draw_sw_init_ctx(NULL,(lv_draw_ctx_t*)&g_ctx);
    g_area.x1=0;g_area.y1=0;g_area.x2=W-1;g_area.y2=H-1;
    g_ctx.base_draw.buf=g_lv;
    g_ctx.base_draw.buf_area=&g_area;
    g_ctx.base_draw.clip_area=&g_area;

    bg_init();
    memcpy(g_gfx,g_bg,sizeof(g_gfx));
    memcpy(g_lv,g_bg,sizeof(g_lv));

    printf("case,n_diff,n_big,max_diff,mean_diff,gfx_us,lv_us,ratio\n");
    for(i=0;i<n;i++){
        char path[256];
        long nd=0, nb=0;
        int mx=0;
        double mean=0.0;
        double g, l;

        memcpy(g_gfx,g_bg,sizeof(g_gfx));
        memcpy(g_lv, g_bg,sizeof(g_lv));
        draw_gfx(&shapes[i],255);
        draw_lv (&shapes[i],255);
        diff_stats(g_gfx,g_lv,&nd,&nb,&mx,&mean);

        snprintf(path,sizeof(path),
                 "M:/ESDBox/test/images/cmp_opa255/%02d_%s.png", i+1, shapes[i].name);
        composite_and_save(path);

        g=bench(&shapes[i],255,1,300);
        l=bench(&shapes[i],255,0,300);
        printf("%s,%ld,%ld,%d,%.3f,%.3f,%.3f,%.2f\n",
               shapes[i].name, nd, nb, mx, mean, g, l, (l>0)?g/l:0.0);
        fflush(stdout);
    }
    return 0;
}
