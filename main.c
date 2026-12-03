/*
 * E-MOTION / IPGUI SDL2 演示入口
 *
 * 只做四件事：
 *   1. 初始化屏幕与 PFB
 *   2. 注册输入源
 *   3. 加载 ipgui_page_emoto 页面
 *   4. 跑主循环 / 可选截图
 */

#define SDL_MAIN_HANDLED

#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ipgui_core.h"
#include "ipgui_screen.h"
#include "ipgui_widget.h"
#include "ipgui_animation.h"
#include "ipgui_input_dispatcher.h"
#include "ipgui_norm_queue.h"
#include "ipgui_page_emoto.h"
#include "ipgui_page_emoto_nav.h"
#include "ipgui_emoto_shared.h"
#include "ipgui_image.h"
#include "sdl_draw.h"

#define DEMO_W 800
#define DEMO_H 480

/* 旧版 demo 控件（widget3/4/5）仍参与编译，需要满足链接符号 */
ipgui_image_data_t wave_img;
ipgui_image_data_t main_bg_img;
ipgui_image_data_t power_img;
ipgui_image_data_t tablelamp_img;
ipgui_image_data_t tablelamp_on_img;

/* sdl_input_event.o 引用的全局输入源 id */
ipgui_input_src_id_t pointer_id;

ipgui_scr_t main_screen;

static ipgui_input_dispatcher_t g_dispatcher;
static ipgui_input_src_id_t     g_input_id = -1;
static int                      g_quit = 0;
static int                      g_snap_now = 0;
static const char              *g_snap_path = "emoto_snapshot.bmp";

static ipgui_err_t demo_input_read(void * priv, ipgui_input_src_evt_t * raw)
{
    SDL_Event ev;

    (void)priv;

    while (SDL_PollEvent(&ev)) {
        if (ev.type == SDL_QUIT) {
            g_quit = 1;
            continue;
        }

        if (ev.type == SDL_KEYDOWN) {
            if (ev.key.keysym.sym == SDLK_ESCAPE) g_quit = 1;
            if (ev.key.keysym.sym == SDLK_s)      g_snap_now = 1;
            continue;
        }

        if (ev.type == SDL_MOUSEBUTTONDOWN || ev.type == SDL_MOUSEBUTTONUP) {
            raw->input_src_id  = g_input_id;
            raw->input_src_evt = (ev.type == SDL_MOUSEBUTTONDOWN)
                ? IPGUI_INPUT_SRC_EVENT_POINTER_PRESS
                : IPGUI_INPUT_SRC_EVENT_POINTER_RELEASE;
            raw->evt_info.pointer_pos.x = ev.button.x;
            raw->evt_info.pointer_pos.y = ev.button.y;
            raw->evt_tick = ipgui_tick_now();
            return IPGUI_ERR_READ_INPUT_SRC_EVT_OK;
        }
    }

    return IPGUI_ERR_READ_INPUT_SRC_EVT_ERR;
}

static int demo_save_snapshot(const char * path)
{
    struct sdl_private_t * priv = &g_sdl_private;
    SDL_Surface * surf;
    int rc;

    if (!priv->renderer) return -1;

    surf = SDL_CreateRGBSurface(0, DEMO_W, DEMO_H, 32,
                                0x00ff0000, 0x0000ff00, 0x000000ff, 0xff000000);
    if (!surf) return -1;

    rc = SDL_RenderReadPixels(priv->renderer, NULL, SDL_PIXELFORMAT_ARGB8888,
                              surf->pixels, surf->pitch);
    if (rc == 0) {
        rc = SDL_SaveBMP(surf, path);
        printf("snapshot saved: %s (%s)\n", path, rc == 0 ? "ok" : SDL_GetError());
    } else {
        printf("SDL_RenderReadPixels failed: %s\n", SDL_GetError());
    }

    SDL_FreeSurface(surf);
    return rc;
}

int main(int argc, char ** argv)
{
    const char * snap_path = NULL;
    u32_t        snap_at   = 0;
    u32_t        start_ms;
    u32_t        last_ms;
    u8_t       * pfb_buf;
    int          i;

    for (i = 1; i < argc; i ++) {
        if (strcmp(argv[i], "--snap") == 0 && i + 1 < argc) {
            snap_path = argv[++ i];
        } else if (strcmp(argv[i], "--at") == 0 && i + 1 < argc) {
            snap_at = (u32_t)atoi(argv[++ i]);
        }
    }
    if (snap_path && snap_at == 0) snap_at = 2600;
    if (snap_path) g_snap_path = snap_path;

    if (ipgui_init() != IPGUI_ERR_OK) {
        printf("ipgui_init failed\n");
        return 1;
    }

    static ipgui_scr_drv_t drv = {
        .pri_data    = &g_sdl_private,
        .xreso       = DEMO_W,
        .yreso       = DEMO_H,
        .put_pixel   = sdl_put_pixel,
        .fill_region = sdl_fill_region,
        .flush       = sdl_flush,
    };

    if (ipgui_screen_init(&main_screen, &drv) != IPGUI_ERR_OK) {
        printf("screen init failed\n");
        return 1;
    }

    if (ipgui_sdl_screen_init(&main_screen) != 0) {
        printf("sdl screen init failed\n");
        return 1;
    }

    /* 整屏 PFB：演示阶段先保证效果，产品化可换成 20~40 行切片 */
    pfb_buf = (u8_t *)malloc((size_t)DEMO_W * DEMO_H * 4 + 64);
    if (!pfb_buf) {
        printf("pfb alloc failed\n");
        return 1;
    }

    if (ipgui_scr_create_pfb(&main_screen, pfb_buf,
                             DEMO_W * DEMO_H * 4 + 64,
                             PIX_FMT_RGBA8888) != IPGUI_ERR_OK) {
        printf("pfb create failed\n");
        return 1;
    }

    ipgui_input_dispatcher_init(&g_dispatcher);

    static ipgui_input_src_t mouse_src = {
        .priv_data = NULL,
        .input_src_event_read_cb = demo_input_read,
    };

    g_input_id = ipgui_dispatcher_register_input_src(&g_dispatcher, &mouse_src);
    ipgui_scr_id_t scr_id = ipgui_dispatcher_register_screen(&g_dispatcher, &main_screen);
    ipgui_bind_input_src_with_screen(&g_dispatcher, g_input_id, scr_id);

    ipgui_page_emoto_init(&main_screen, IPGUI_EMOTO_PAGE_RIDE);
    ipgui_page_emoto_nav_init(&main_screen, IPGUI_EMOTO_PAGE_NAV);
    ipgui_screen_page_switch(&main_screen, IPGUI_EMOTO_PAGE_RIDE);

    start_ms = SDL_GetTicks();
    last_ms  = start_ms;

    while (!g_quit) {
        u32_t now_ms = SDL_GetTicks();
        u32_t delta  = now_ms - last_ms;
        u32_t j;

        last_ms = now_ms;

        for (j = 0; j < delta && j < 50; j ++) {
            ipgui_tick_inc();
        }

        {
            ipgui_input_src_evt_t raw;
            while (demo_input_read(NULL, &raw) == IPGUI_ERR_READ_INPUT_SRC_EVT_OK) {
                ipgui_norm_queue_post(&g_dispatcher.evt_queue, &raw, sizeof(raw));
            }
        }

        ipgui_dispatch_input_event(&g_dispatcher);
        ipgui_anim_update_all();
        ipgui_page_emoto_tick();
        ipgui_screen_render(&main_screen);

        if (snap_path && (SDL_GetTicks() - start_ms >= snap_at)) {
            demo_save_snapshot(g_snap_path);
            break;
        }
        if (g_snap_now) {
            demo_save_snapshot(g_snap_path);
            g_snap_now = 0;
        }

        {
            u32_t frame_ms = SDL_GetTicks() - now_ms;
            if (frame_ms < 16) SDL_Delay(16 - frame_ms);
        }
    }

    printf("demo exit\n");
    return 0;
}
