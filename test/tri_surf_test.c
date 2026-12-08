/* 三角形 surf 裁剪测试：100 种三角形（大量部分/完全出界），
 * 左 gfx、右 LVGL 并排生成 PNG，用于确认裁剪后的渲染是否正确。 */
#include <stdio.h>
#include <string.h>
#include <stdint.h>

#include "ipgui_core.h"
#include "ipgui_draw_triangle.h"

#include "lvgl.h"
#include "draw/sw/lv_draw_sw.h"
#include "core/lv_refr.h"
#include "lodepng.h"

#define W 800
#define H 480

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

static void gfx_tri(int x1,int y1,int x2,int y2,int x3,int y3)
{
    ipgui_point_t p1,p2,p3; ipgui_triangle_style_t st;
    p1.x=x1;p1.y=y1;p2.x=x2;p2.y=y2;p3.x=x3;p3.y=y3;
    memset(&st,0,sizeof(st));
    st.paint.type=IPGUI_PAINT_COLOR; st.paint.src.color=g_color;
    st.opacity=255; st.blend_mode=IPGUI_BLEND_NORMAL;
    ipgui_draw_triangle(&g_surf,(ipgui_aabb_t*)0,&p1,&p2,&p3,&st);
}

static void lv_tri(int x1,int y1,int x2,int y2,int x3,int y3)
{
    lv_draw_rect_dsc_t dsc; lv_point_t p[3];
    lv_draw_rect_dsc_init(&dsc);
    dsc.bg_color=lv_color_hex(0xFF4020); dsc.bg_opa=255;
    dsc.radius=0; dsc.blend_mode=LV_BLEND_MODE_NORMAL;
    p[0].x=(lv_coord_t)x1;p[0].y=(lv_coord_t)y1;
    p[1].x=(lv_coord_t)x2;p[1].y=(lv_coord_t)y2;
    p[2].x=(lv_coord_t)x3;p[2].y=(lv_coord_t)y3;
    lv_draw_triangle((lv_draw_ctx_t*)&g_ctx,&dsc,p);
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
    static const char * cat_name[10] = {
        "inside", "out_left", "out_right", "out_top", "out_bottom",
        "corner_lt", "corner_rb", "outside", "huge", "sliver"
    };
    lv_disp_t * disp;
    int k;

    if (ipgui_mem_module_init() != IPGUI_ERR_OK) { printf("mem init failed\n"); return 1; }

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

    printf("idx,cat,x1,y1,x2,y2,x3,y3,mismatch\n");
    for (k = 0; k < 100; k ++) {
        int c = k % 10, s = k / 10;
        int x1,y1,x2,y2,x3,y3;
        char path[256];

        switch (c) {
        case 0: /* 完全在 surf 内 */
            x1 =  80 + s*55;  y1 =  70 + s*25;
            x2 = x1 + 150;    y2 = y1 + 60;
            x3 = x1 + 50;     y3 = y1 + 180;
            break;
        case 1: /* 左侧出界 */
            x1 = -60 - s*25;  y1 =  40 + s*40;
            x2 = 100 + s*30;  y2 =  60 + s*40;
            x3 = -20 - s*10;  y3 = 420 - s*20;
            break;
        case 2: /* 右侧出界 */
            x1 = 860 + s*15;  y1 =  50 + s*40;
            x2 = 700 - s*30;  y2 =  70 + s*40;
            x3 = 820 + s*5;   y3 = 400 - s*20;
            break;
        case 3: /* 上方出界 */
            x1 = 150 + s*45;  y1 = -60 - s*30;
            x2 = 600 - s*30;  y2 = 120 + s*30;
            x3 = 300 + s*20;  y3 = -20 - s*10;
            break;
        case 4: /* 下方出界 */
            x1 = 180 + s*40;  y1 = 540 + s*20;
            x2 = 620 - s*35;  y2 = 380 - s*25;
            x3 = 350 + s*15;  y3 = 500 + s*10;
            break;
        case 5: /* 左上角出界 */
            x1 = -100 - s*20; y1 = -50 - s*15;
            x2 = 150 + s*40;  y2 =  40 + s*20;
            x3 = -60 - s*10;  y3 = 150 + s*30;
            break;
        case 6: /* 右下角出界 */
            x1 = 880 + s*10;  y1 = 520 + s*10;
            x2 = 650 - s*40;  y2 = 430 - s*25;
            x3 = 830;         y3 = 380 - s*30;
            break;
        case 7: /* 完全在 surf 外 */
            if (s < 3)      { x1=-600+s*100; y1=100; x2=-300+s*100; y2=300; x3=-150+s*100; y3=150; }
            else if (s < 5) { x1=900+s*100;  y1=100; x2=1100+s*100; y2=300; x3=1250+s*100; y3=150; }
            else if (s < 7) { x1=100; y1=-600+s*100; x2=400; y2=-420+s*100; x3=250; y3=-350+s*100; }
            else if (s < 9) { x1=100; y1=560+s*100; x2=400; y2=700+s*100; x3=250; y3=620+s*100; }
            else            { x1=-3000; y1=-3000; x2=4000; y2=-3500; x3=-1000; y3=5000; }
            break;
        case 8: /* 巨大三角形，完全覆盖/部分覆盖 surf */
            x1 = -2000 + s*100; y1 =  240;
            x2 =  2800 - s*100; y2 =  240;
            x3 =   400;         y3 = -1500 + s*150;
            break;
        default: /* 细长三角形，横/竖穿边界 */
            if (s < 5) {
                x1 = -200 - s*20; y1 = 100 + s*60;
                x2 = 1000 + s*20; y2 = 110 + s*60;
                x3 =  300;        y3 = 106 + s*60;
            } else {
                x1 = 120 + s*90;  y1 = -200 - (s-5)*20;
                x2 = 130 + s*90;  y2 =  700 + (s-5)*20;
                x3 = 126 + s*90;  y3 =  300;
            }
            break;
        }

        memcpy(g_gfx, g_bg, sizeof(g_gfx));
        memcpy(g_lv,  g_bg, sizeof(g_lv));

        gfx_tri(x1,y1,x2,y2,x3,y3);
        lv_tri (x1,y1,x2,y2,x3,y3);

        snprintf(path, sizeof(path), "M:/ESDBox/test/images/tri_surf/%03d_%s.png",
                 k + 1, cat_name[c]);
        composite_and_save(path);

        /* 结构性对比：判断“是否被三角形覆盖”的像素是否一致（AA 边缘差异会记入 mismatch） */
        {
            int x, y;
            long mism = 0;
            for (y = 0; y < H; y ++) for (x = 0; x < W; x ++) {
                const uint8_t * pg = g_gfx + ((size_t)y * W + x) * 4;
                const uint8_t * pl = g_lv  + ((size_t)y * W + x) * 4;
                int cg = (pg[2] > 180) && (pg[1] < 120);
                int cl = (pl[2] > 180) && (pl[1] < 120);
                if (cg != cl) mism ++;
            }
            printf("%d,%s,%d,%d,%d,%d,%d,%d,%ld\n", k + 1, cat_name[c], x1,y1,x2,y2,x3,y3, mism);
        }
        fflush(stdout);
    }

    return 0;
}
