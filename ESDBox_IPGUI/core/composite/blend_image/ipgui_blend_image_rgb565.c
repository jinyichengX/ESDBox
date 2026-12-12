#include "ipgui_blend_image.h"
#include "ipgui_memory.h"

/* bgr565/BGR565 packed blend 公共掩码 */
#define MASK_RB     0xf81fU   /* 位15:11 + 位4:0，即高5位和低5位 */
#define MASK_G      0x07e0U   /* 位10:5，中间6位 */
#define MASK_MUL_RB 0x3e07c0U /* MASK_RB << 6，乘以最大alpha(64)后的范围 */
#define MASK_MUL_G  0x1f800U  /* MASK_G  << 6 */

__IPGUI_API__ void ipgui_blend_image_rgb565(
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
   
    if (opacity >= 254) {
        u32_t row_bytes = (u32_t)x_span * 2 /* sizeof(rgb565) */;

        for (u32_t y = 0; y < y_span; y ++) {
            ipgui_memcpy(dest_cr_buf, img_buf, row_bytes);
            dest_cr_buf += dest_stride;
            img_buf     += img_stride;
        }
        return;
    } else {
        u32_t a6  = ((u32_t)opacity + 2U) >> 2;
        u32_t ia6 = 64U - a6;

        for (u32_t y = 0; y < y_span; y ++) {
            const u16_t * s = (const u16_t *)img_buf;
            u16_t       * d = (u16_t *)dest_cr_buf;

            for (u32_t i = 0; i < x_span; i ++) {
                u32_t fg = s[i];
                u32_t bg = d[i];
                u32_t out_rb = (((fg & MASK_RB) * a6) >> 6) + (((bg & MASK_RB) * ia6) >> 6);
                u32_t out_g  = (((fg & MASK_G)  * a6) >> 6) + (((bg & MASK_G)  * ia6) >> 6);
                d[i] = (u16_t)((out_rb & MASK_RB) | (out_g & MASK_G));
            }
            dest_cr_buf += dest_stride;
            img_buf     += img_stride;
        }
        return;
    }
}