#include "ipgui_blend_color.h"
#include "ipgui_conf.h"
#include "ipgui_memory.h"
#include "ipgui_debug.h"
#include "ipgui_mask_gradient.h"

extern const u16_t g_inv_tbl[256];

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

/* solid color convert to rgba8888, must ignore color's alpha */
__IPGUI_STATIC__ u32_t ipgui_solid_color_2_rgba8888(ipgui_color_t color, u8_t * rgba8888)
{
    /* memory: [R][G][B][A] */
    *(u32_t *)rgba8888 =
#if IPGUI_ENDIAN_LITTLE == 1
    ((u32_t)IPGUI_COLOR_R(color)) \
    | ((u32_t)IPGUI_COLOR_G(color) << 8) \
    | ((u32_t)IPGUI_COLOR_B(color) << 16) \
    | 0xff000000U;
#else
    ((u32_t)IPGUI_COLOR_R(color) << 24) \
    | ((u32_t)IPGUI_COLOR_G(color) << 16) \
    | ((u32_t)IPGUI_COLOR_B(color) << 8) \
    | 0x000000ffU;
#endif
    return 4;
}

__IPGUI_API__ void ipgui_fill_rgba8888(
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

        u32_t fmt_size = ipgui_solid_color_2_rgba8888(combined, solid_pix);
        if ((fmt_size > sizeof(solid_pix)) || (fmt_size > pix_size)) {
            ipgui_dbg_error("solid_pix buffer is not enough or pix_size is too small");
            return;  /* 缓冲区不足或者格式太大，大于支持的像素大小 */
        }

        if (fmt_size == pix_size) {
            /* fill first row first */
            u8_t * first_row = dest_cr_buf;

            /* rgba8888 bgra8888 argb8888 rgba8888 */
            u32_t val;
            MEMCPY4(&val, solid_pix);
            u32_t * p = (u32_t *)dest_cr_buf;
            for (ipgui_coord_t i = 0; i < x_span; i++)
                * p ++ = val;

            if (x_span * pix_size == stride) { /* 整个surf都要被填充 */
#if 0
                ipgui_memcpy(dest_cr_buf + stride, first_row, stride * (y_span - 1));重叠拷贝，有点危险，在下面换个写法
#else
                ipgui_coord_t copied = 1;
                while (copied < y_span) {
                    ipgui_coord_t n = y_span - copied;
                    if (n > copied) n = copied;
                    ipgui_memcpy(first_row + copied * stride,
                                  first_row,
                                  (u32_t)(n * stride));
                    copied += n;
                }
#endif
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

        u32_t ia   = 255 - IPGUI_COLOR_A(combined);
        u32_t fg_r = IPGUI_COLOR_R(combined);
        u32_t fg_g = IPGUI_COLOR_G(combined);
        u32_t fg_b = IPGUI_COLOR_B(combined);

#if USE_INV_TABLE == 1
#define IPGUI_UNPREMUL(v, a12)  (((v) * g_inv_tbl[(a12)]) >> 8)
#else
#define IPGUI_UNPREMUL(v, a12)  ((a12) ? (((u32_t)(v) << 8) / (u32_t)(a12)) : 0)
#endif

#if IPGUI_ENDIAN_LITTLE == 1
#define IPGUI_U_RGBA(cr,r,g,b,a) do{r=(cr)&0xff;g=((cr)>>8)&0xff;b=((cr)>>16)&0xff;a=((cr)>>24)&0xff;}while(0)
#define IPGUI_P_RGBA(r12,g12,b12,a12) ((r12)|((g12)<<8)|((b12)<<16)|((a12)<<24))
#else
#define IPGUI_U_RGBA(cr,r,g,b,a) do{r=((cr)>>24)&0xff;g=((cr)>>16)&0xff;b=((cr)>>8)&0xff;a=(cr)&0xff;}while(0)
#define IPGUI_P_RGBA(r12,g12,b12,a12) (((r12)<<24)|((g12)<<16)|((b12)<<8)|(a12))
#endif
        for (y = 0; y < y_span; y ++) {
            u8_t * d = dest_cr_buf;
            for (x = 0; x < x_span; x ++) {
                u32_t cr = *(u32_t *)d; u32_t a, r, g, b;
                IPGUI_U_RGBA(cr, r, g, b, a);
                u32_t a12 = 255 - (((255 - a) * ia) >> 8);
                u32_t r12 = ((r * a * ia) >> 16) + fg_r;
                u32_t g12 = ((g * a * ia) >> 16) + fg_g;
                u32_t b12 = ((b * a * ia) >> 16) + fg_b;
                r12 = IPGUI_UNPREMUL(r12, a12); g12 = IPGUI_UNPREMUL(g12, a12); b12 = IPGUI_UNPREMUL(b12, a12);
                if (r12 > 255) r12 = 255; if (g12 > 255) g12 = 255; if (b12 > 255) b12 = 255;
                *(u32_t *)d = IPGUI_P_RGBA(r12, g12, b12, a12);
                d += pix_size;
            }
            dest_cr_buf += stride;
        }
#undef IPGUI_P_ABGR
    }
}

/* builtin color(premultiplied) blend with rgba8888 \
 * rgba8888 is background color
 */
__IPGUI_STATIC__ __IPGUI_INLINE__ void ipgui_builtin_premultiplied_color_blend_to_rgba8888(
    ipgui_color_t color, u8_t * rgba8888, ipgui_blend_mode_t blend_mode)
{
    /* unused parameter */
    (void) blend_mode;
    
    u32_t cr = *(u32_t *)rgba8888;
    u32_t alpha, r, g, b;

#if IPGUI_ENDIAN_LITTLE == 1
    /* little endian memory: [R][G][B][A] → cr = 0xAABBGGRR */
    /*                       [0][1][2][3]                   */
    r     =  cr        & 0xff;
    g     = (cr >>  8) & 0xff;
    b     = (cr >> 16) & 0xff;
    alpha = (cr >> 24) & 0xff;
#else
    /* big endian memory: [R][G][B][A] → cr = 0xRRGGBBAA */
    /*                    [0][1][2][3]                   */
    r     = (cr >> 24) & 0xff;
    g     = (cr >> 16) & 0xff;
    b     = (cr >>  8) & 0xff;
    alpha =  cr        & 0xff;
#endif

    u32_t ialpha2 = 255 - IPGUI_COLOR_A(color);
    u32_t alpha12 = 255 - (((255 - alpha) * ialpha2) >> 8);

    u32_t r12 = ((r * alpha * ialpha2) >> 16) + IPGUI_COLOR_R(color);
    u32_t g12 = ((g * alpha * ialpha2) >> 16) + IPGUI_COLOR_G(color);
    u32_t b12 = ((b * alpha * ialpha2) >> 16) + IPGUI_COLOR_B(color);

#if USE_INV_TABLE == 0
    r12 = alpha12 ? (r12 << 8) / alpha12 : 0;
    g12 = alpha12 ? (g12 << 8) / alpha12 : 0;
    b12 = alpha12 ? (b12 << 8) / alpha12 : 0;
#else
    r12 = (r12 * g_inv_tbl[alpha12]) >> 8;
    g12 = (g12 * g_inv_tbl[alpha12]) >> 8;
    b12 = (b12 * g_inv_tbl[alpha12]) >> 8;
#endif

    if (r12 > 255) r12 = 255;
    if (g12 > 255) g12 = 255;
    if (b12 > 255) b12 = 255;

#if IPGUI_ENDIAN_LITTLE == 1
    *(u32_t *)rgba8888 = r12 | (g12 << 8) | (b12 << 16) | (alpha12 << 24);
#else
    *(u32_t *)rgba8888 = (r12 << 24) | (g12 << 16) | (b12 << 8) | alpha12;
#endif
}

__IPGUI_API__ void ipgui_blend_rgba8888(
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
        ipgui_fill_rgba8888(surf, clip, dest, color, opacity, blend_mode);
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

          u32_t fmt_size = ipgui_solid_color_2_rgba8888(combined, solid_pix);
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
                  ipgui_solid_color_2_rgba8888(pc, solid_pix);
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
                          ipgui_builtin_premultiplied_color_blend_to_rgba8888(premult, d, blend_mode);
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
                  ipgui_solid_color_2_rgba8888(pc, solid_pix);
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
                          ipgui_builtin_premultiplied_color_blend_to_rgba8888(premult, d, blend_mode);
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
                    ipgui_builtin_premultiplied_color_blend_to_rgba8888(premult, &dest_cr_buf[row_pix_off], blend_mode);
                }
                mask_last = mask_now;
                row_pix_off += pix_size;
            }

            dest_cr_buf += stride;
            mask_row += mask_stride;
        }
    }
}
