#ifndef IPGUI_TRANSFORM_H
#define IPGUI_TRANSFORM_H

#ifdef __cplusplus
extern "C" {
#endif

#include "ipgui_math.h"
#include "ipgui_prim.h"

/* some fixed macros */
#ifndef IPGUI_FIXED_BITS
#define IPGUI_FIXED_BITS 10 /* 建议不要改动 */
#endif

#ifndef IPGUI_FIXED_PRECI
#define IPGUI_FIXED_PRECI (1 << IPGUI_FIXED_BITS) /* 像素精度1/(1 << 10) = 1/1024 ≈ 0.000976 */
#endif

#ifndef IPGUI_FIXED_MASK
#define IPGUI_FIXED_MASK ((~0U) << IPGUI_FIXED_BITS)
#endif

#ifndef IPGUI_FIXED_HALF
#define IPGUI_FIXED_HALF  (1 << (IPGUI_FIXED_BITS - 1))
#endif

/* 计算定点数前面的整数点（向负无穷方向） */
#ifndef IPGUI_FIXED_FLOOR
#define IPGUI_FIXED_FLOOR(fixed_val) ((fixed_val) >> IPGUI_FIXED_BITS)
#endif

/* 计算定点数后面的整数点（向正无穷方向） */
#ifndef IPGUI_FIXED_CEIL
#define IPGUI_FIXED_CEIL(fixed_val) ((fixed_val + IPGUI_FIXED_PRECI - 1) >> IPGUI_FIXED_BITS)
#endif

typedef struct {
  /* T = |a  b|
   *     |c  d|
   */
  ipgui_scoord_t      a, b, c, d;
}ipgui_trans_mat_t;

typedef struct {
  ipgui_point_t pivot; /* a transformation center, the relative coordinate to image */
  ipgui_trans_mat_t mat;
}ipgui_trans_t;

__IPGUI_STATIC__ ipgui_scoord_t fixed_mult(ipgui_scoord_t a, ipgui_scoord_t b)
{
  s8_t sign = 1;
  ipgui_scoord_t c;
  
  /* 处理符号，转为正数计算 */
  if (a < 0) { a = -a; sign = -sign; }
  if (b < 0) { b = -b; sign = -sign; }
  
  /* 计算：c = (a * b + 0.5) >> IPGUI_FIXED_BITS */
  c = (ipgui_scoord_t)(((s64_t)a * b + IPGUI_FIXED_HALF) >> IPGUI_FIXED_BITS);
  
  return (sign > 0) ? c : -c;
}

__IPGUI_STATIC__ void ipgui_trans_init(ipgui_trans_t * trans)
{
  trans->pivot.x = 0;
  trans->pivot.y = 0;
  trans->mat.a = IPGUI_FIXED_PRECI;
  trans->mat.b = 0;
  trans->mat.c = 0;
  trans->mat.d = IPGUI_FIXED_PRECI;
}

__IPGUI_STATIC__ void ipgui_trans_pivot_set(ipgui_trans_t * trans, ipgui_point_t p)
{
  trans->pivot = p;
}

/* vector P and transform matrix T1 and T2
 * P1 = T1·P
 * P2 = T2·P1
 * then P2 = T2·T1·P
*/

__IPGUI_STATIC__ void ipgui_trans_scale_set(ipgui_trans_t * trans, float sx, float sy)
{
  /* T = |sx  0 |
   *     |0   sy|
   */
  ipgui_scoord_t fsx, fsy;
  ipgui_scoord_t a, b, c, d;

  fsx = (ipgui_scoord_t)(sx * (float)IPGUI_FIXED_PRECI);
  fsy = (ipgui_scoord_t)(sy * (float)IPGUI_FIXED_PRECI);
  a = trans->mat.a;
  b = trans->mat.b;
  c = trans->mat.c;
  d = trans->mat.d;

  trans->mat.a = fixed_mult(a, fsx);
  trans->mat.b = fixed_mult(b, fsx);
  trans->mat.c = fixed_mult(c, fsy);
  trans->mat.d = fixed_mult(d, fsy);
}

__IPGUI_STATIC__ void ipgui_trans_rotate_degree_set(ipgui_trans_t * trans, int deg/* 0-360 is a period */)
{
  /* T = |cos(θ)  -sin(θ)|
   *     |sin(θ)   cos(θ)|
   */
  ipgui_scoord_t a, b, c, d;
  a = trans->mat.a;
  b = trans->mat.b;
  c = trans->mat.c;
  d = trans->mat.d;
  // deg = -deg; /* convert to screen coordinate */
  trans->mat.a = ((a * ipgui_cos(deg) - c * ipgui_sin(deg)) + 16384) / 32768;
  trans->mat.b = ((b * ipgui_cos(deg) - d * ipgui_sin(deg)) + 16384) / 32768;
  trans->mat.c = ((a * ipgui_sin(deg) + c * ipgui_cos(deg)) + 16384) / 32768;
  trans->mat.d = ((b * ipgui_sin(deg) + d * ipgui_cos(deg)) + 16384) / 32768;
}

/* 上下翻转 */
__IPGUI_STATIC__ void ipgui_trans_reflect_y_set(ipgui_trans_t * trans)
{
  /* T = |1  0 |
   *     |0  -1|
   */
  ipgui_scoord_t c, d;
  c = trans->mat.c;
  d = trans->mat.d;

  trans->mat.c = -c;
  trans->mat.d = -d;
}

/* 左右翻转 */
__IPGUI_STATIC__ void ipgui_trans_reflect_x_set(ipgui_trans_t * trans)
{
  /* T = |-1  0|
   *     |0   1|
   */
  ipgui_scoord_t a, b;
  a = trans->mat.a;
  b = trans->mat.b;

  trans->mat.a = -a;
  trans->mat.b = -b;
}

#ifdef __cplusplus
}
#endif

#endif