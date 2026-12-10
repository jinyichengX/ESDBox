#include "ipgui_blend_color.h"
#include "ipgui_conf.h"
#include "ipgui_memory.h"
#include "ipgui_debug.h"
#include "ipgui_mask_gradient.h"

#if defined(__GNUC__) || defined(__clang__)
  #define MEMCPY2(d, s) __builtin_memcpy((d), (s), 2)
  #define MEMCPY3(d, s) __builtin_memcpy((d), (s), 3)
  #define MEMCPY4(d, s) __builtin_memcpy((d), (s), 4)
#else
__IPGUI_STATIC__ __IPGUI_INLINE__ void memcpy2(u8_t * d, const u8_t * s) { d[0] = s[0]; d[1] = s[1]; }
__IPGUI_STATIC__ __IPGUI_INLINE__ void memcpy3(u8_t * d, const u8_t * s) { d[0] = s[0]; d[1] = s[1]; d[2] = s[2]; }
__IPGUI_STATIC__ __IPGUI_INLINE__ void memcpy4(u8_t * d, const u8_t * s) { d[0] = s[0]; d[1] = s[1]; d[2] = s[2]; d[3] = s[3]; }
  #define MEMCPY2(d, s) memcpy2((d), (s))
  #define MEMCPY3(d, s) memcpy3((d), (s))
  #define MEMCPY4(d, s) memcpy4((d), (s))
#endif

/* solid color convert to rgb888, must ignore color's alpha */
__IPGUI_STATIC__ u32_t ipgui_solid_color_2_rgb888(ipgui_color_t color, u8_t * rgb888)
{
    rgb888[0] = IPGUI_COLOR_R(color);
    rgb888[1] = IPGUI_COLOR_G(color);
    rgb888[2] = IPGUI_COLOR_B(color);
    return 3;
}

__IPGUI_API__ void ipgui_fill_rgb888(
    ipgui_surf_t * surf, 
    ipgui_aabb_t * clip,
    ipgui_aabb_t * dest, 
    ipgui_color_t color, 
    u8_t opacity,
    ipgui_blend_mode_t blend_mode)
{
    if ((!dest) || (!surf) || (opacity < 3))
        return;
    
    ipgui_aabb_t fill_aabb;
    if(0 != ipgui_aabb_overlap(&fill_aabb, dest, &(surf->surf)))
        return;
    
    if (clip) {
        if(0 != ipgui_aabb_overlap(&fill_aabb, &fill_aabb, clip))
            return;
    }

    ipgui_coord_t x, y, x_span, y_span;
    s8_t pix_size;
    s32_t stride;
    u8_t * dest_cr_buf;

    x = fill_aabb.start.x - surf->surf.start.x;
    y = fill_aabb.start.y - surf->surf.start.y;
    dest_cr_buf = ipgui_surf_color_get(surf, x, y);
    x_span = ipgui_aabb_width(&fill_aabb);
    y_span = ipgui_aabb_height(&fill_aabb);
    pix_size = surf->pix_size;
    stride = surf->stride;

    /* combine color and opacity */
    ipgui_color_t combined = ipgui_color_combine_opacity(&color, opacity);

    if (IPGUI_COLOR_A(combined) > 252) {
        u8_t solid_pix[8];

        u32_t fmt_size = ipgui_solid_color_2_rgb888(combined, solid_pix);
        if ((fmt_size > sizeof(solid_pix)) || (fmt_size > pix_size)) {
            ipgui_dbg_error("solid_pix buffer is not enough or pix_size is too small");
            return;  /* 缓冲区不足或者格式太大，大于支持的像素大小 */
        }

        if (fmt_size == pix_size) {
            /* fill first row first */
            u8_t * first_row = dest_cr_buf;

            u8_t *p = dest_cr_buf;
            for (ipgui_coord_t i = 0; i < x_span; i++) {
                p[0] = solid_pix[0];
                p[1] = solid_pix[1];
                p[2] = solid_pix[2];
                p += 3;
            }
            if (x_span * pix_size == stride) { /* 整个surf都要被填充 */
                ipgui_coord_t copied = 1;
                while (copied < y_span) {
                    ipgui_coord_t n = y_span - copied;
                    if (n > copied) n = copied;
                    ipgui_memcpy(first_row + copied * stride,
                                  first_row,
                                  (u32_t)(n * stride));
                    copied += n;
                }
            } else {
                /* copy first row to left rows */
                for (y = 1; y < y_span; y ++) {
                    dest_cr_buf += stride;
                    ipgui_memcpy(dest_cr_buf, first_row, x_span * pix_size);
                }
            }
        } else if (fmt_size < pix_size) {
            for (y = 0; y < y_span; y ++) {
                u8_t *p = dest_cr_buf;
                for (ipgui_coord_t i = 0; i < x_span; i ++) {
                    for (u32_t j = 0; j < fmt_size; j ++) {
                        p[j] = solid_pix[j];
                    }
                    p += pix_size;
                }

                /* go to the next row */
                dest_cr_buf += stride;
            }
        } else { /* 实际上走不到这里，前面就已经过滤掉了 */
            ipgui_dbg_error("err: fmt_size is larger than surf's pix_size!");
            return;
        }
    } else {
        /* premultiply color */
        combined = ipgui_color_premultiply(&combined);

        u32_t ia8  = 255 - IPGUI_COLOR_A(combined);
        u32_t fg_r = IPGUI_COLOR_R(combined);
        u32_t fg_g = IPGUI_COLOR_G(combined);
        u32_t fg_b = IPGUI_COLOR_B(combined);

        for (y = 0; y < y_span; y ++) {
            u8_t * d = dest_cr_buf;
            for (x = 0; x < x_span; x ++) {
                d[0] = (u8_t)(fg_r + ((ia8 * d[0]) >> 8));
                d[1] = (u8_t)(fg_g + ((ia8 * d[1]) >> 8));
                d[2] = (u8_t)(fg_b + ((ia8 * d[2]) >> 8));
                d += pix_size;
            }
            dest_cr_buf += stride;
        }
    }
}

/* builtin color(premultiplied) blend with rgb888 \
 * rgb888 is background color
 */
__IPGUI_STATIC__ __IPGUI_INLINE__ void ipgui_builtin_premultiplied_color_blend_to_rgb888(
    ipgui_color_t color, u8_t * rgb888, ipgui_blend_mode_t blend_mode)
{
    /* unused parameter */
    (void) blend_mode;

    u8_t ialpha = 255 - IPGUI_COLOR_A(color);

    /* r */
    rgb888[0] = IPGUI_COLOR_R(color) + (u8_t)((ialpha * rgb888[0]) >> 8);
    /* g */
    rgb888[1] = IPGUI_COLOR_G(color) + (u8_t)((ialpha * rgb888[1]) >> 8);
    /* b */
    rgb888[2] = IPGUI_COLOR_B(color) + (u8_t)((ialpha * rgb888[2]) >> 8);
}

__IPGUI_API__ void ipgui_blend_rgb888(
    ipgui_surf_t * surf,
    ipgui_aabb_t * clip,
    ipgui_aabb_t * dest,
    ipgui_color_t color,
    u8_t opacity,
    u8_t * mask,      /* mask覆盖mask_aabb区域 */
    ipgui_aabb_t * mask_aabb,  /* mask对应的坐标区域，必须大于或等于dest区域 */
    ipgui_blend_mode_t blend_mode)
{
    if ((!dest) || (!surf) || (opacity < 3))
        return;

    /* mask为空时退化为纯色填充 */
    if (!mask) {
        ipgui_fill_rgb888(surf, clip, dest, color, opacity, blend_mode);
        return;
    }

    if (!mask_aabb)
        return;

    ipgui_aabb_t blend_aabb;
    if (0 != ipgui_aabb_overlap(&blend_aabb, dest, &(surf->surf)))
        return;

    if (clip) {
        if (0 != ipgui_aabb_overlap(&blend_aabb, &blend_aabb, clip))
            return;
    }

    ipgui_coord_t x, y, x_span, y_span;
    s8_t pix_size;
    s32_t stride;
    u8_t * dest_cr_buf;

    x = blend_aabb.start.x - surf->surf.start.x;
    y = blend_aabb.start.y - surf->surf.start.y;
    dest_cr_buf = ipgui_surf_color_get(surf, x, y);
    x_span = ipgui_aabb_width(&blend_aabb);
    y_span = ipgui_aabb_height(&blend_aabb);
    pix_size = surf->pix_size;
    stride = surf->stride;

    ipgui_coord_t mask_stride = ipgui_aabb_width(mask_aabb);
    ipgui_coord_t mask_x0 = blend_aabb.start.x - mask_aabb->start.x;
    ipgui_coord_t mask_y0 = blend_aabb.start.y - mask_aabb->start.y;
    u8_t * mask_row = mask + mask_y0 * mask_stride + mask_x0;

    s32_t row_pix_off;
    u8_t mask_last, mask_now;

    ipgui_color_t combined = ipgui_color_combine_opacity(&color, opacity);
     if (IPGUI_COLOR_A(combined) > 252) {
          u8_t solid_pix[8];

          u32_t fmt_size = ipgui_solid_color_2_rgb888(combined, solid_pix);
          if ((fmt_size > sizeof(solid_pix)) || (fmt_size > pix_size)) {
              ipgui_dbg_error("solid_pix buffer is not enough or pix_size is too small");
              return;  /* 缓冲区不足或者格式太大，大于支持的像素大小 */
          }

          if (fmt_size == pix_size) {
              ipgui_color_t premult;
              u8_t mask_opa_comb;
              int k;
              int full_solid = (255 == IPGUI_COLOR_A(color)) && (255 == opacity);
              if (full_solid) {
                  /* 直写用预乘后的颜色, 与上一版 blend(premult) 结果对齐(差<=2) */
                  ipgui_color_t pc = ipgui_color_combine_opacity_and_premultiply(&color, opacity);
                  ipgui_solid_color_2_rgb888(pc, solid_pix);
              }
              for (y = 0; y < y_span; y ++) {
                  u8_t * d = dest_cr_buf;
                  mask_last = 0;
                  x = 0;
                  while (x < x_span) {
                      /* mask32 优化: 一次读 4 个 mask 字节 */
                      if (x + 4 <= x_span) {
                          u32_t m32;
                          MEMCPY4(&m32, mask_row + x);
                          if (0 == m32) {             /* 4 个全透明, 整体跳过 */
                              x += 4; d += 4 * pix_size; continue;
                          }
                          if (full_solid && (0xFFFFFFFFU == m32)) { /* 4 个全不透明, 直写 4 个 solid */
                              for (k = 0; k < 4; k ++) {
                                  if (4 == pix_size) MEMCPY4(d, solid_pix);
                                  else if (2 == pix_size) MEMCPY2(d, solid_pix);
                                  else { d[0]=solid_pix[0]; d[1]=solid_pix[1]; d[2]=solid_pix[2]; }
                                  d += pix_size;
                              }
                              mask_last = 255;
                              x += 4; continue;
                          }
                      }
                      mask_now = mask_row[x];
                      if (full_solid && (255 == mask_now)) {
                          /* 全不透明: 直接写 solid */
                          if (4 == pix_size) MEMCPY4(d, solid_pix);
                          else if (2 == pix_size) MEMCPY2(d, solid_pix);
                          else { d[0]=solid_pix[0]; d[1]=solid_pix[1]; d[2]=solid_pix[2]; }
                      } else if (mask_now > 2) {
                          if (mask_last != mask_now) {
                              mask_opa_comb = (u8_t)(((u32_t)opacity * mask_now + 128) >> 8);
                              premult = ipgui_color_combine_opacity_and_premultiply(&color, mask_opa_comb);
                          }
                          ipgui_builtin_premultiplied_color_blend_to_rgb888(premult, d, blend_mode);
                      }
                      mask_last = mask_now;
                      d += pix_size;
                      x ++;
                  }
                  dest_cr_buf += stride;
                  mask_row += mask_stride;
              }
          } else {
              ipgui_color_t premult;
              u8_t mask_opa_comb;
              u32_t j;
              int full_solid = (255 == IPGUI_COLOR_A(color)) && (255 == opacity);
              if (full_solid) {
                  /* 直写用预乘后的颜色, 与上一版 blend(premult) 结果对齐(差<=2) */
                  ipgui_color_t pc = ipgui_color_combine_opacity_and_premultiply(&color, opacity);
                  ipgui_solid_color_2_rgb888(pc, solid_pix);
              }
              for (y = 0; y < y_span; y ++) {
                  u8_t * d = dest_cr_buf;
                  mask_last = 0;
                  x = 0;
                  while (x < x_span) {
                      if (x + 4 <= x_span) {
                          u32_t m32;
                          MEMCPY4(&m32, mask_row + x);
                          if (0 == m32) { x += 4; d += 4 * pix_size; continue; }
                      }
                      mask_now = mask_row[x];
                      if (full_solid && (255 == mask_now)) {
                          for (j = 0; j < fmt_size; j ++) d[j] = solid_pix[j];
                      } else if (mask_now > 2) {
                          if (mask_last != mask_now) {
                              mask_opa_comb = (u8_t)(((u32_t)opacity * mask_now + 128) >> 8);
                              premult = ipgui_color_combine_opacity_and_premultiply(&color, mask_opa_comb);
                          }
                          ipgui_builtin_premultiplied_color_blend_to_rgb888(premult, d, blend_mode);
                      }
                      mask_last = mask_now;
                      d += pix_size;
                      x ++;
                  }
                  dest_cr_buf += stride;
                  mask_row += mask_stride;
              }
          }
    } else {
        ipgui_color_t premult;
        u8_t mask_opa_comb;
        for (y = 0; y < y_span; y ++) {
            row_pix_off = 0;
            mask_last = 0;
            for (x = 0; x < x_span; x ++) {
                mask_now = mask_row[x];

                if (mask_now > 2) {
                    if (mask_last != mask_now) {
                        /* re-calculate premult color
                        */
                        mask_opa_comb =
                            (u8_t)(((u32_t)opacity * mask_now + 128) >> 8);
                    
                        premult = ipgui_color_combine_opacity_and_premultiply(
                            &color, mask_opa_comb);
                    }
                    ipgui_builtin_premultiplied_color_blend_to_rgb888(premult, &dest_cr_buf[row_pix_off], blend_mode);
                }
                mask_last = mask_now;
                row_pix_off += pix_size;
            }

            dest_cr_buf += stride;
            mask_row += mask_stride;
        }
    }
}
