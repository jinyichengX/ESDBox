#ifndef IPGUI_MATH3D_H
#define IPGUI_MATH3D_H

#ifdef __cplusplus
extern "C" {
#endif

#include "ipgui_utils.h"
#include "ipgui_types.h"

/* 3D 基础数学类型：向量、矩阵。
 * 矩阵统一为行主序（m[row][col]），点/向量按列向量参与变换：
 *   v' = M * v
 * 平移量位于 m[0][3] / m[1][3] / m[2][3]。
 * 相机为右手坐标系，观察方向为 -Z，投影后的 clip 空间同 OpenGL（z ∈ [-w, w]）。
 */

typedef struct {
    float x, y;
} ipgui_v2_t;

typedef struct {
    float x, y, z;
} ipgui_v3_t;

typedef struct {
    float x, y, z, w;
} ipgui_v4_t;

typedef struct {
    float m[4][4];
} ipgui_mat4_t;

/* ---------------- 向量 ---------------- */

__IPGUI_API__ ipgui_v2_t ipgui_v2_make(float x, float y);
__IPGUI_API__ ipgui_v3_t ipgui_v3_make(float x, float y, float z);
__IPGUI_API__ ipgui_v3_t ipgui_v3_add(ipgui_v3_t a, ipgui_v3_t b);
__IPGUI_API__ ipgui_v3_t ipgui_v3_sub(ipgui_v3_t a, ipgui_v3_t b);
__IPGUI_API__ ipgui_v3_t ipgui_v3_scale(ipgui_v3_t v, float s);
__IPGUI_API__ float    ipgui_v3_dot(ipgui_v3_t a, ipgui_v3_t b);
__IPGUI_API__ ipgui_v3_t ipgui_v3_cross(ipgui_v3_t a, ipgui_v3_t b);
__IPGUI_API__ float    ipgui_v3_length(ipgui_v3_t v);
__IPGUI_API__ ipgui_v3_t ipgui_v3_normalize(ipgui_v3_t v);

/* ---------------- 矩阵 ---------------- */

__IPGUI_API__ ipgui_mat4_t ipgui_mat4_identity(void);
__IPGUI_API__ ipgui_mat4_t ipgui_mat4_mul(const ipgui_mat4_t *a,
                                          const ipgui_mat4_t *b);
__IPGUI_API__ ipgui_mat4_t ipgui_mat4_translate(float x, float y, float z);
__IPGUI_API__ ipgui_mat4_t ipgui_mat4_scale(float x, float y, float z);
__IPGUI_API__ ipgui_mat4_t ipgui_mat4_rotate_x(float radians);
__IPGUI_API__ ipgui_mat4_t ipgui_mat4_rotate_y(float radians);
__IPGUI_API__ ipgui_mat4_t ipgui_mat4_rotate_z(float radians);
__IPGUI_API__ ipgui_mat4_t ipgui_mat4_rotate_axis(ipgui_v3_t axis, float radians);

/* 右手坐标系透视投影，near_z > 0，fov_y 为弧度 */
__IPGUI_API__ ipgui_mat4_t ipgui_mat4_perspective(float fov_y, float aspect,
                                                  float near_z, float far_z);
__IPGUI_API__ ipgui_mat4_t ipgui_mat4_ortho(float left, float right,
                                            float bottom, float top,
                                            float near_z, float far_z);
__IPGUI_API__ ipgui_mat4_t ipgui_mat4_look_at(ipgui_v3_t eye,
                                              ipgui_v3_t target,
                                              ipgui_v3_t up);

__IPGUI_API__ ipgui_v4_t ipgui_mat4_mul_v4(const ipgui_mat4_t *m,
                                           const ipgui_v4_t *v);
__IPGUI_API__ ipgui_v3_t ipgui_mat4_transform_point(const ipgui_mat4_t *m,
                                                    ipgui_v3_t p);
__IPGUI_API__ ipgui_v3_t ipgui_mat4_transform_dir(const ipgui_mat4_t *m,
                                                  ipgui_v3_t d);

#ifdef __cplusplus
}
#endif

#endif
