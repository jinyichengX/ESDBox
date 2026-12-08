/* 三角形专项对比：当前 gfx vs LVGL 8.3.11
 * 每种三角形生成 PNG（左 gfx、右 LVGL），并计时。 */
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <windows.h>

#include "ipgui_core.h"
#include "ipgui_color.h"
#include "ipgui_blend.h"
#include "ipgui_draw_triangle.h"

#include "lvgl.h"
#include "draw/sw/lv_draw_sw.h"
#include "core/lv_refr.h"
#include "lodepng.h"

#define W 800
#define H 480

extern ipgui_err_t ipgui_mem_module_init(void);

typedef struct {
    const char * name;
    int x1, y1, x2, y2, x3, y3;
} tri_t;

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

static void gfx_tri(int x1,int y1,int x2,int y2,int x3,int y3,int opa)
{
    ipgui_point_t p1,p2,p3; ipgui_triangle_style_t st;
    p1.x=x1;p1.y=y1;p2.x=x2;p2.y=y2;p3.x=x3;p3.y=y3;
    memset(&st,0,sizeof(st));
    st.paint.type=IPGUI_PAINT_COLOR; st.paint.src.color=g_color;
    st.opacity=(u8_t)opa; st.blend_mode=IPGUI_BLEND_NORMAL;
    ipgui_draw_triangle(&g_surf,(ipgui_aabb_t*)0,&p1,&p2,&p3,&st);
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

static double bench(const tri_t * t,int opa,int is_gfx,int iters)
{
    LARGE_INTEGER t0,t1; int i;
    for(i=0;i<20;i++){
        if(is_gfx) gfx_tri(t->x1,t->y1,t->x2,t->y2,t->x3,t->y3,opa);
        else       lv_tri (t->x1,t->y1,t->x2,t->y2,t->x3,t->y3,opa);
    }
    QueryPerformanceCounter(&t0);
    for(i=0;i<iters;i++){
        if(is_gfx) gfx_tri(t->x1,t->y1,t->x2,t->y2,t->x3,t->y3,opa);
        else       lv_tri (t->x1,t->y1,t->x2,t->y2,t->x3,t->y3,opa);
    }
    QueryPerformanceCounter(&t1);
    return (double)(t1.QuadPart-t0.QuadPart)*1000000.0/g_freq.QuadPart/iters;
}

static void composite_and_save(const char * path)
{
    int x, y;
    for (y = 0; y < H; y ++) {
        for (x = 0; x < W; x ++) {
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

    unsigned char * png = NULL;
    size_t pngsize = 0;
    unsigned err = lodepng_encode_memory(
        &png, &pngsize, g_out, W * 2 + 4, H, LCT_RGBA, 8);
    if (!err && png) {
        FILE * f = fopen(path, "wb");
        if (f) {
            fwrite(png, 1, pngsize, f);
            fclose(f);
        }
    }
    if (png) lv_mem_free(png);
}

int main(void)
{
    static const tri_t tris[] = {
        /* 等边/等腰：尖朝上、朝下，大中小 */
        { "tri_up_big",      400,  60, 140, 420, 660, 420 },
        { "tri_down_big",    400, 420, 140,  60, 660,  60 },
        { "tri_up_mid",      400, 120, 280, 360, 520, 360 },
        { "tri_down_mid",    400, 360, 280, 120, 520, 120 },
        /* 直角三角形：四个方向 */
        { "tri_right_tl",    160, 120, 600, 120, 160, 440 },
        { "tri_right_bl",    160, 120, 600, 440, 160, 440 },
        { "tri_right_tr",    640, 120, 200, 120, 640, 440 },
        { "tri_right_br",    640, 120, 200, 440, 640, 440 },
        /* 钝角 / 锐角 / 一般斜三角形 */
        { "tri_obtuse",      100, 300, 700, 160, 520, 260 },
        { "tri_acute",       200, 400, 300, 100, 600, 350 },
        { "tri_scalene",     120, 160, 660, 220, 380, 420 },
        /* 尺寸跨度 */
        { "tri_small_32",    400, 240, 432, 242, 414, 272 },
        { "tri_small_64",    380, 228, 444, 246, 412, 294 },
        { "tri_tiny_4px",    400, 240, 404, 240, 400, 244 },
        /* 扁 / 高 / 极窄 */
        { "tri_wide_600x40", 100, 240, 700, 240, 400, 200 },
        { "tri_wide_600x41", 100, 240, 700, 240, 400, 281 },
        { "tri_tall_40x400", 400,  60, 421, 440, 379, 440 },
        { "tri_skinny_600x8",100, 240, 700, 240, 400, 248 },
        { "tri_sliver_1px",  100, 240, 700, 240, 400, 241 },
        /* 顶点顺序反转（同一形状，绕向不同） */
        { "tri_up_big_rev",  400,  60, 660, 420, 140, 420 },
        /* 部分出界 */
        { "tri_offscr_right",600, 100, 920, 240, 600, 380 },
        { "tri_offscr_left",-120, 100, 200, 240,-120, 380 },
        { "tri_offscr_corner",-100,-100, 140,  40,  40, 180 },
        /* 共线退化 */
        { "tri_collinear",   100, 240, 700, 240, 400, 240 },
    };
    const int n=(int)(sizeof(tris)/sizeof(tris[0]));
    static const int opas[2]={255,100};
    int i,o;
    lv_disp_t * disp;

    QueryPerformanceFrequency(&g_freq);
    if (ipgui_mem_module_init()!=IPGUI_ERR_OK){printf("mem init failed\n");return 1;}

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

    printf("case,opa,gfx_us,lv_us,ratio\n");
    for(o=0;o<2;o++){
        int opa=opas[o];
        for(i=0;i<n;i++){
            char path[256];
            memcpy(g_gfx,g_bg,sizeof(g_gfx));
            memcpy(g_lv, g_bg,sizeof(g_lv));
            gfx_tri(tris[i].x1,tris[i].y1,tris[i].x2,tris[i].y2,tris[i].x3,tris[i].y3,opa);
            lv_tri (tris[i].x1,tris[i].y1,tris[i].x2,tris[i].y2,tris[i].x3,tris[i].y3,opa);
            snprintf(path,sizeof(path),"M:/ESDBox/test/images/tri/opa%d_%02d_%s.png",
                     opa,i+1,tris[i].name);
            composite_and_save(path);

            double g=bench(&tris[i],opa,1,500);
            double l=bench(&tris[i],opa,0,500);
            printf("%s,%d,%.3f,%.3f,%.2f\n",tris[i].name,opa,g,l,(l>0)?g/l:0.0);
            fflush(stdout);
        }
    }
    return 0;
}
