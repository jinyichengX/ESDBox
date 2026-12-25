#include "ipgui_math3d.h"
#include <math.h>

__IPGUI_API__ ipgui_v2_t ipgui_v2_make(float x, float y)
{
    ipgui_v2_t v;
    v.x = x;
    v.y = y;
    return v;
}

__IPGUI_API__ ipgui_v3_t ipgui_v3_make(float x, float y, float z)
{
    ipgui_v3_t v;
    v.x = x;
    v.y = y;
    v.z = z;
    return v;
}

__IPGUI_API__ ipgui_v3_t ipgui_v3_add(ipgui_v3_t a, ipgui_v3_t b)
{
    return ipgui_v3_make(a.x + b.x, a.y + b.y, a.z + b.z);
}

__IPGUI_API__ ipgui_v3_t ipgui_v3_sub(ipgui_v3_t a, ipgui_v3_t b)
{
    return ipgui_v3_make(a.x - b.x, a.y - b.y, a.z - b.z);
}

__IPGUI_API__ ipgui_v3_t ipgui_v3_scale(ipgui_v3_t v, float s)
{
    return ipgui_v3_make(v.x * s, v.y * s, v.z * s);
}

__IPGUI_API__ float ipgui_v3_dot(ipgui_v3_t a, ipgui_v3_t b)
{
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

__IPGUI_API__ ipgui_v3_t ipgui_v3_cross(ipgui_v3_t a, ipgui_v3_t b)
{
    return ipgui_v3_make(a.y * b.z - a.z * b.y,
                         a.z * b.x - a.x * b.z,
                         a.x * b.y - a.y * b.x);
}

__IPGUI_API__ float ipgui_v3_length(ipgui_v3_t v)
{
    return sqrtf(ipgui_v3_dot(v, v));
}

__IPGUI_API__ ipgui_v3_t ipgui_v3_normalize(ipgui_v3_t v)
{
    float len = ipgui_v3_length(v);

    if (len <= 1.0e-8f)
        return ipgui_v3_make(0.0f, 0.0f, 0.0f);

    return ipgui_v3_scale(v, 1.0f / len);
}

__IPGUI_API__ ipgui_mat4_t ipgui_mat4_identity(void)
{
    ipgui_mat4_t m;
    s32_t i, j;

    for (i = 0; i < 4; i++)
        for (j = 0; j < 4; j++)
            m.m[i][j] = (i == j) ? 1.0f : 0.0f;

    return m;
}

__IPGUI_API__ ipgui_mat4_t ipgui_mat4_mul(const ipgui_mat4_t *a,
                                          const ipgui_mat4_t *b)
{
    ipgui_mat4_t out;
    s32_t i, j, k;

    for (i = 0; i < 4; i++) {
        for (j = 0; j < 4; j++) {
            float sum = 0.0f;
            for (k = 0; k < 4; k++)
                sum += a->m[i][k] * b->m[k][j];
            out.m[i][j] = sum;
        }
    }
    return out;
}

__IPGUI_API__ ipgui_mat4_t ipgui_mat4_translate(float x, float y, float z)
{
    ipgui_mat4_t m = ipgui_mat4_identity();

    m.m[0][3] = x;
    m.m[1][3] = y;
    m.m[2][3] = z;
    return m;
}

__IPGUI_API__ ipgui_mat4_t ipgui_mat4_scale(float x, float y, float z)
{
    ipgui_mat4_t m = ipgui_mat4_identity();

    m.m[0][0] = x;
    m.m[1][1] = y;
    m.m[2][2] = z;
    return m;
}

__IPGUI_API__ ipgui_mat4_t ipgui_mat4_rotate_x(float radians)
{
    ipgui_mat4_t m = ipgui_mat4_identity();
    float c = cosf(radians);
    float s = sinf(radians);

    m.m[1][1] = c;
    m.m[1][2] = -s;
    m.m[2][1] = s;
    m.m[2][2] = c;
    return m;
}

__IPGUI_API__ ipgui_mat4_t ipgui_mat4_rotate_y(float radians)
{
    ipgui_mat4_t m = ipgui_mat4_identity();
    float c = cosf(radians);
    float s = sinf(radians);

    m.m[0][0] = c;
    m.m[0][2] = s;
    m.m[2][0] = -s;
    m.m[2][2] = c;
    return m;
}

__IPGUI_API__ ipgui_mat4_t ipgui_mat4_rotate_z(float radians)
{
    ipgui_mat4_t m = ipgui_mat4_identity();
    float c = cosf(radians);
    float s = sinf(radians);

    m.m[0][0] = c;
    m.m[0][1] = -s;
    m.m[1][0] = s;
    m.m[1][1] = c;
    return m;
}

__IPGUI_API__ ipgui_mat4_t ipgui_mat4_rotate_axis(ipgui_v3_t axis,
                                                  float radians)
{
    ipgui_mat4_t m = ipgui_mat4_identity();
    float len = ipgui_v3_length(axis);
    float x, y, z, c, s, t;

    if (len <= 1.0e-8f)
        return m;

    x = axis.x / len;
    y = axis.y / len;
    z = axis.z / len;
    c = cosf(radians);
    s = sinf(radians);
    t = 1.0f - c;

    m.m[0][0] = t * x * x + c;
    m.m[0][1] = t * x * y - s * z;
    m.m[0][2] = t * x * z + s * y;
    m.m[1][0] = t * x * y + s * z;
    m.m[1][1] = t * y * y + c;
    m.m[1][2] = t * y * z - s * x;
    m.m[2][0] = t * x * z - s * y;
    m.m[2][1] = t * y * z + s * x;
    m.m[2][2] = t * z * z + c;
    return m;
}

__IPGUI_API__ ipgui_mat4_t ipgui_mat4_perspective(float fov_y, float aspect,
                                                  float near_z, float far_z)
{
    ipgui_mat4_t m = ipgui_mat4_identity();
    float f;

    if (fov_y <= 0.0f || fov_y >= 3.1415926f ||
        aspect <= 0.0f || near_z <= 0.0f || far_z <= near_z)
        return m;

    f = 1.0f / tanf(fov_y * 0.5f);

    m.m[0][0] = f / aspect;
    m.m[1][1] = f;
    m.m[2][2] = -(far_z + near_z) / (far_z - near_z);
    m.m[2][3] = -(2.0f * far_z * near_z) / (far_z - near_z);
    m.m[3][2] = -1.0f;
    m.m[3][3] = 0.0f;
    return m;
}

__IPGUI_API__ ipgui_mat4_t ipgui_mat4_ortho(float left, float right,
                                            float bottom, float top,
                                            float near_z, float far_z)
{
    ipgui_mat4_t m = ipgui_mat4_identity();

    if (right == left || top == bottom || far_z == near_z)
        return m;

    m.m[0][0] = 2.0f / (right - left);
    m.m[0][3] = -(right + left) / (right - left);
    m.m[1][1] = 2.0f / (top - bottom);
    m.m[1][3] = -(top + bottom) / (top - bottom);
    m.m[2][2] = -2.0f / (far_z - near_z);
    m.m[2][3] = -(far_z + near_z) / (far_z - near_z);
    return m;
}

__IPGUI_API__ ipgui_mat4_t ipgui_mat4_look_at(ipgui_v3_t eye,
                                              ipgui_v3_t target,
                                              ipgui_v3_t up)
{
    ipgui_mat4_t m = ipgui_mat4_identity();
    ipgui_v3_t f = ipgui_v3_normalize(ipgui_v3_sub(target, eye));
    ipgui_v3_t s = ipgui_v3_normalize(ipgui_v3_cross(f, up));
    ipgui_v3_t u;

    if (ipgui_v3_length(f) <= 1.0e-8f || ipgui_v3_length(s) <= 1.0e-8f)
        return m;

    u = ipgui_v3_cross(s, f);

    m.m[0][0] = s.x;
    m.m[0][1] = s.y;
    m.m[0][2] = s.z;
    m.m[0][3] = -ipgui_v3_dot(s, eye);

    m.m[1][0] = u.x;
    m.m[1][1] = u.y;
    m.m[1][2] = u.z;
    m.m[1][3] = -ipgui_v3_dot(u, eye);

    m.m[2][0] = -f.x;
    m.m[2][1] = -f.y;
    m.m[2][2] = -f.z;
    m.m[2][3] = ipgui_v3_dot(f, eye);

    return m;
}

__IPGUI_API__ ipgui_v4_t ipgui_mat4_mul_v4(const ipgui_mat4_t *m,
                                           const ipgui_v4_t *v)
{
    ipgui_v4_t out;

    out.x = m->m[0][0] * v->x + m->m[0][1] * v->y +
            m->m[0][2] * v->z + m->m[0][3] * v->w;
    out.y = m->m[1][0] * v->x + m->m[1][1] * v->y +
            m->m[1][2] * v->z + m->m[1][3] * v->w;
    out.z = m->m[2][0] * v->x + m->m[2][1] * v->y +
            m->m[2][2] * v->z + m->m[2][3] * v->w;
    out.w = m->m[3][0] * v->x + m->m[3][1] * v->y +
            m->m[3][2] * v->z + m->m[3][3] * v->w;
    return out;
}

__IPGUI_API__ ipgui_v3_t ipgui_mat4_transform_point(const ipgui_mat4_t *m,
                                                    ipgui_v3_t p)
{
    ipgui_v4_t in;
    ipgui_v4_t out;

    in.x = p.x;
    in.y = p.y;
    in.z = p.z;
    in.w = 1.0f;
    out = ipgui_mat4_mul_v4(m, &in);

    if (fabsf(out.w) <= 1.0e-8f)
        return ipgui_v3_make(out.x, out.y, out.z);

    return ipgui_v3_make(out.x / out.w, out.y / out.w, out.z / out.w);
}

__IPGUI_API__ ipgui_v3_t ipgui_mat4_transform_dir(const ipgui_mat4_t *m,
                                                  ipgui_v3_t d)
{
    ipgui_v3_t out;

    out.x = m->m[0][0] * d.x + m->m[0][1] * d.y + m->m[0][2] * d.z;
    out.y = m->m[1][0] * d.x + m->m[1][1] * d.y + m->m[1][2] * d.z;
    out.z = m->m[2][0] * d.x + m->m[2][1] * d.y + m->m[2][2] * d.z;
    return out;
}
