#include "ipgui_blend_image.h"
#include "ipgui_conf.h"
#include "ipgui_memory.h"

#define DIV_255(x) (((x) + 1 + ((x) >> 8)) >> 8)

extern const u16_t g_inv_tbl[256];

__IPGUI_API__ void ipgui_blend_image_argb8888(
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

    for (u32_t y = 0; y < y_span; y ++) {
        const u32_t * s = (const u32_t *)img_buf;
        u32_t       * d = (u32_t *)dest_cr_buf;

        for (u32_t i = 0; i < x_span; i ++) {
            u32_t fv = s[i]; u32_t sa, sr, sg, sb;
#if IPGUI_ENDIAN_LITTLE == 1
            sa = fv & 0xff; sr = (fv >> 8) & 0xff; sg = (fv >> 16) & 0xff; sb = (fv >> 24) & 0xff;
#else
            sa = (fv >> 24) & 0xff; sr = (fv >> 16) & 0xff; sg = (fv >> 8) & 0xff; sb = fv & 0xff;
#endif
            u32_t combined_a = DIV_255((u32_t)sa * opacity);

            u32_t cr = d[i]; u32_t da, dr, dg, db;
#if IPGUI_ENDIAN_LITTLE == 1
            da = cr & 0xff; dr = (cr >> 8) & 0xff; dg = (cr >> 16) & 0xff; db = (cr >> 24) & 0xff;
#else
            da = (cr >> 24) & 0xff; dr = (cr >> 16) & 0xff; dg = (cr >> 8) & 0xff; db = cr & 0xff;
#endif
            u32_t ia2  = 255 - combined_a;
            u32_t bg_w = DIV_255(da * ia2);
            u32_t a12  = 255 - DIV_255((255 - da) * ia2);
            u32_t r12  = DIV_255(dr * bg_w) + DIV_255((u32_t)sr * combined_a);
            u32_t g12  = DIV_255(dg * bg_w) + DIV_255((u32_t)sg * combined_a);
            u32_t b12  = DIV_255(db * bg_w) + DIV_255((u32_t)sb * combined_a);
#if USE_INV_TABLE == 1
            r12 = (r12 * g_inv_tbl[a12]) >> 8;
            g12 = (g12 * g_inv_tbl[a12]) >> 8;
            b12 = (b12 * g_inv_tbl[a12]) >> 8;
#else
            r12 = a12 ? (r12 << 8) / a12 : 0;
            g12 = a12 ? (g12 << 8) / a12 : 0;
            b12 = a12 ? (b12 << 8) / a12 : 0;
#endif
            if (r12 > 255) r12 = 255; if (g12 > 255) g12 = 255; if (b12 > 255) b12 = 255;
#if IPGUI_ENDIAN_LITTLE == 1
            d[i] = a12 | (r12 << 8) | (g12 << 16) | (b12 << 24);
#else
            d[i] = (a12 << 24) | (r12 << 16) | (g12 << 8) | b12;
#endif
        }
        dest_cr_buf += dest_stride;
        img_buf     += img_stride;
    }
}
