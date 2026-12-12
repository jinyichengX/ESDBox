#include "ipgui_blend_image.h"
#include "ipgui_conf.h"
#include "ipgui_memory.h"

#define DIV_255(x) (((x) + 1 + ((x) >> 8)) >> 8)

__IPGUI_API__ void ipgui_blend_image_rgb888(
    ipgui_coord_t       dest_stride,
    ipgui_coord_t       img_stride,
    ipgui_coord_t       x_span,
    ipgui_coord_t       y_span,
    u8_t              * dest_cr_buf,
    u8_t              * img_buf,
    u8_t                opacity,
    ipgui_blend_mode_t  blend_mode)
{
    (void)blend_mode;

    if (opacity == 255) {
        u32_t row_bytes = (u32_t)x_span * 3 /* sizeof(rgb888) */;

        for (u32_t y = 0; y < y_span; y ++) {
            ipgui_memcpy(dest_cr_buf, img_buf, row_bytes);
            dest_cr_buf += dest_stride;
            img_buf     += img_stride;
        }
        return;
    } else {
        u32_t ia = 255U - (u32_t)opacity;

        for (u32_t y = 0; y < y_span; y ++) {
            const u8_t * s = img_buf;
            u8_t       * d = dest_cr_buf;

            for (u32_t i = 0; i < x_span; i ++) {
                d[0] = (u8_t)DIV_255((u32_t)s[0] * opacity + (u32_t)d[0] * ia);
                d[1] = (u8_t)DIV_255((u32_t)s[1] * opacity + (u32_t)d[1] * ia);
                d[2] = (u8_t)DIV_255((u32_t)s[2] * opacity + (u32_t)d[2] * ia);
                s += 3;
                d += 3;
            }
            dest_cr_buf += dest_stride;
            img_buf     += img_stride;
        }
        return;
    }
}
