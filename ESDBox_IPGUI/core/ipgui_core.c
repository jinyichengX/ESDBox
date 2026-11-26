#include "ipgui_memory.h"
#include "ipgui_timer.h"
#include "ipgui_bmp_dec.h"
#include "ipgui_gradient_color.h"
#include "ipgui_draw_polygon.h"
#include "ipgui_screen.h"

ipgui_err_t ipgui_bmp_dec_module_init(void);
__IPGUI_API__ __IPGUI_INIT__ ipgui_err_t ipgui_init(void)
{
    ipgui_err_t err;

    err = ipgui_mem_module_init();
    if (err != IPGUI_ERR_OK)
        return err;

    // err = ipgui_timer_moudle_init();
    // if (err != IPGUI_ERR_OK)
    //     return err;

    err = ipgui_bmp_dec_module_init();
    if (err != IPGUI_ERR_OK)
        return err;

    err = ipgui_polygon_ras_init(&g_ras);
    if (err != IPGUI_ERR_OK)
        return err;
#if IPGUI_GRADIENT_LUT_EN == 1
    ipgui_gradient_lut_init();
#endif

    return IPGUI_ERR_OK;
}

/* 周期调用 */
__IPGUI_API__ ipgui_core_loop(ipgui_scr_t * scr, ipgui_tick_t tick)
{
    // ipgui_input_src_evt_t evt;
    // while (input_src.input_src_event_read_cb(input_src.priv_data, &evt)
    //         == IPGUI_ERR_READ_INPUT_SRC_EVT_OK) {
    //     if (ipgui_norm_queue_post(&dispatcher.evt_queue, &evt, sizeof(evt))
    //         != IPGUI_ERR_OK) { /* 队列满，按产品策略处理 */ }
    // }
    // ipgui_dispatch_input_event(&dispatcher);
    // ipgui_anim_update_all();
    // ipgui_screen_render(&screen);
}