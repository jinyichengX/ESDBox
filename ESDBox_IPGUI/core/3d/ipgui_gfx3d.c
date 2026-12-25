#include "ipgui_gfx3d.h"
#include "ipgui_conf.h"
#include "ipgui_utils.h"
#include "ipgui_blend_color.h"
#include "ipgui_blend_mode.h"

#include <math.h>

extern premult_blend_func_t premult_blend_table[PIX_FMT_MAX];

#if defined(__GNUC__)
#define IPGUI_3D_HOT static inline __attribute__((always_inline))
#else
#define IPGUI_3D_HOT static inline
#endif

static ipgui_color_t color_make(u8_t r, u8_t g, u8_t b, u8_t a)
{
    ipgui_color_t c;
    c.r = r;
    c.g = g;
    c.b = b;
    c.a = a;
    return c;
}

/* ---------------- 相机 ---------------- */

__IPGUI_API__ void ipgui_camera3d_init(ipgui_camera3d_t *cam,
                                       ipgui_v3_t eye,
                                       ipgui_v3_t target,
                                       ipgui_v3_t up,
                                       float fov_y,
                                       float near_z,
                                       float far_z)
{
    if (!cam)
        return;

    cam->eye = eye;
    cam->target = target;
    cam->up = up;
    cam->fov_y = fov_y;
    cam->near_z = near_z;
    cam->far_z = far_z;
}

__IPGUI_API__ void ipgui_camera3d_view(const ipgui_camera3d_t *cam,
                                       ipgui_mat4_t *view)
{
    if (!cam || !view)
        return;

    *view = ipgui_mat4_look_at(cam->eye, cam->target, cam->up);
}

__IPGUI_API__ void ipgui_camera3d_projection(const ipgui_camera3d_t *cam,
                                             float aspect,
                                             ipgui_mat4_t *projection)
{
    if (!cam || !projection)
        return;

    *projection = ipgui_mat4_perspective(cam->fov_y, aspect,
                                         cam->near_z, cam->far_z);
}

/* ---------------- 上下文 ---------------- */

static s32_t effective_bounds(const ipgui_render3d_t *r, ipgui_aabb_t *bounds)
{
    ipgui_aabb_t clip;

    if (!r || !r->surf || !r->surf->color || !bounds)
        return 0;

    if (r->surf->surf.end.x < r->surf->surf.start.x ||
        r->surf->surf.end.y < r->surf->surf.start.y)
        return 0;

    clip = r->clip;
    if (clip.end.x < clip.start.x || clip.end.y < clip.start.y)
        return 0;

    /* ipgui_aabb_overlap: 返回 0 表示有交集 */
    if (0 != ipgui_aabb_overlap(bounds, &clip, &r->surf->surf))
        return 0;

    return 1;
}

__IPGUI_API__ void ipgui_render3d_begin(ipgui_render3d_t *r,
                                        ipgui_surf_t *surf,
                                        const ipgui_aabb_t *clip,
                                        ipgui_depth3d_t *depth)
{
    if (!r)
        return;

    r->surf = surf;
    r->depth = depth;
    r->view = ipgui_mat4_identity();
    r->projection = ipgui_mat4_identity();
    r->camera_pos = ipgui_v3_make(0.0f, 0.0f, 0.0f);
    r->ambient = color_make(0x40, 0x40, 0x40, 255);

    r->lights[0].type = IPGUI_LIGHT3D_DIRECTIONAL;
    r->lights[0].position = ipgui_v3_make(0.0f, 0.0f, 1.0f);
    r->lights[0].color = color_make(255, 255, 255, 255);
    r->lights[0].intensity = 1.0f;
    r->lights[0].range = 0.0f;
    r->light_count = 1;

    r->fog_color = color_make(0, 0, 0, 255);
    r->fog_start = 0.0f;
    r->fog_end = 0.0f;
    r->flags = 0;

    if (surf) {
        ipgui_aabb_t clip_copy;

        r->viewport = surf->surf;
        if (clip) {
            clip_copy = *clip;
            if (0 != ipgui_aabb_overlap(&r->clip, &clip_copy, &surf->surf)) {
                /* 无交集：设置为空矩形 */
                r->clip.start.x = 1;
                r->clip.start.y = 1;
                r->clip.end.x = 0;
                r->clip.end.y = 0;
            }
        } else {
            r->clip = surf->surf;
        }
    } else {
        r->viewport.start.x = r->viewport.start.y = 0;
        r->viewport.end.x = r->viewport.end.y = -1;
        r->clip = r->viewport;
    }
}

__IPGUI_API__ void ipgui_render3d_set_camera(ipgui_render3d_t *r,
                                             const ipgui_camera3d_t *cam,
                                             const ipgui_aabb_t *viewport)
{
    float w, h, aspect;

    if (!r || !cam)
        return;

    if (viewport)
        r->viewport = *viewport;
    else if (r->surf)
        r->viewport = r->surf->surf;

    r->camera_pos = cam->eye;
    ipgui_camera3d_view(cam, &r->view);

    w = (float)(r->viewport.end.x - r->viewport.start.x + 1);
    h = (float)(r->viewport.end.y - r->viewport.start.y + 1);
    aspect = (w > 0.0f && h > 0.0f) ? (w / h) : 1.0f;
    ipgui_camera3d_projection(cam, aspect, &r->projection);
}

__IPGUI_API__ void ipgui_render3d_set_light(ipgui_render3d_t *r,
                                            ipgui_v3_t direction,
                                            ipgui_color_t ambient,
                                            ipgui_color_t light)
{
    if (!r)
        return;

    r->ambient = ambient;
    r->lights[0].type = IPGUI_LIGHT3D_DIRECTIONAL;
    r->lights[0].position = direction;
    r->lights[0].color = light;
    r->lights[0].intensity = 1.0f;
    r->lights[0].range = 0.0f;
    r->light_count = 1;
}

__IPGUI_API__ void ipgui_render3d_set_lights(ipgui_render3d_t *r,
                                             const ipgui_light3d_t *lights,
                                             u32_t count)
{
    u32_t i;

    if (!r)
        return;

    if (!lights)
        count = 0;
    if (count > IPGUI_3D_MAX_LIGHTS)
        count = IPGUI_3D_MAX_LIGHTS;

    for (i = 0; i < count; i++)
        r->lights[i] = lights[i];
    r->light_count = count;
}

__IPGUI_API__ void ipgui_render3d_set_fog(ipgui_render3d_t *r,
                                          ipgui_color_t color,
                                          float start,
                                          float end)
{
    if (!r)
        return;

    r->fog_color = color;
    r->fog_start = start;
    r->fog_end = end;
    if (end > start)
        r->flags |= IPGUI_RENDER3D_FOG;
    else
        r->flags &= ~(u32_t)IPGUI_RENDER3D_FOG;
}

__IPGUI_API__ void ipgui_render3d_clear_color(ipgui_render3d_t *r,
                                              ipgui_color_t color)
{
    ipgui_aabb_t bounds;

    if (!r || !r->surf || !effective_bounds(r, &bounds))
        return;

    ipgui_fill_color(r->surf, &bounds, &bounds, color, 255, IPGUI_BLEND_NORMAL);
}

__IPGUI_API__ void ipgui_render3d_clear_depth(ipgui_render3d_t *r,
                                              u16_t depth)
{
    ipgui_aabb_t bounds;
    ipgui_coord_t sw, sh, x, y;

    if (!r || !r->depth || !r->depth->buf || !effective_bounds(r, &bounds))
        return;

    sw = r->surf->surf.end.x - r->surf->surf.start.x + 1;
    sh = r->surf->surf.end.y - r->surf->surf.start.y + 1;
    if (r->depth->width != sw || r->depth->height != sh)
        return;

    for (y = bounds.start.y; y <= bounds.end.y; y++) {
        u16_t *row = r->depth->buf +
                     (u32_t)(y - r->surf->surf.start.y) * r->depth->width;
        for (x = bounds.start.x; x <= bounds.end.x; x++)
            row[(u32_t)(x - r->surf->surf.start.x)] = depth;
    }
}

/* ---------------- 纹理采样 ---------------- */

static u32_t texture_bpp(ipgui_pix_fmt_t fmt)
{
    switch (fmt) {
    case PIX_FMT_RGB565:
    case PIX_FMT_BGR565:
        return 2;
    case PIX_FMT_RGB888:
    case PIX_FMT_BGR888:
        return 3;
    default:
        return 4;
    }
}

IPGUI_3D_HOT s32_t texture_wrap(s32_t v, s32_t size, u32_t flags)
{
    if (size <= 0)
        return 0;

    if (flags & IPGUI_TEXTURE3D_CLAMP) {
        if (v < 0)
            return 0;
        if (v >= size)
            return size - 1;
        return v;
    }
    if (flags & IPGUI_TEXTURE3D_MIRROR) {
        s32_t period = size * 2;
        v %= period;
        if (v < 0)
            v += period;
        if (v >= size)
            v = period - 1 - v;
        return v;
    }
    v %= size;
    if (v < 0)
        v += size;
    return v;
}

static void texture_fetch_texel(const ipgui_texture3d_t *tex,
                                s32_t x, s32_t y, float out_rgba[4])
{
    u32_t bpp = texture_bpp(tex->format);
    const u8_t *p = tex->pixels +
                    ((u32_t)y * (u32_t)tex->width + (u32_t)x) * bpp;

    out_rgba[3] = 255.0f;

    switch (tex->format) {
    case PIX_FMT_RGB565: {
#if IPGUI_ENDIAN_LITTLE == 1
        u16_t v = (u16_t)((u16_t)p[0] | ((u16_t)p[1] << 8));
#else
        u16_t v = (u16_t)(((u16_t)p[0] << 8) | (u16_t)p[1]);
#endif
        u32_t r5 = (v >> 11) & 0x1F;
        u32_t g6 = (v >> 5) & 0x3F;
        u32_t b5 = v & 0x1F;
        out_rgba[0] = (float)((r5 * 255u + 15u) / 31u);
        out_rgba[1] = (float)((g6 * 255u + 31u) / 63u);
        out_rgba[2] = (float)((b5 * 255u + 15u) / 31u);
        break;
    }
    case PIX_FMT_BGR565: {
#if IPGUI_ENDIAN_LITTLE == 1
        u16_t v = (u16_t)((u16_t)p[0] | ((u16_t)p[1] << 8));
#else
        u16_t v = (u16_t)(((u16_t)p[0] << 8) | (u16_t)p[1]);
#endif
        u32_t b5 = (v >> 11) & 0x1F;
        u32_t g6 = (v >> 5) & 0x3F;
        u32_t r5 = v & 0x1F;
        out_rgba[0] = (float)((r5 * 255u + 15u) / 31u);
        out_rgba[1] = (float)((g6 * 255u + 31u) / 63u);
        out_rgba[2] = (float)((b5 * 255u + 15u) / 31u);
        break;
    }
    case PIX_FMT_RGB888:
        out_rgba[0] = (float)p[0];
        out_rgba[1] = (float)p[1];
        out_rgba[2] = (float)p[2];
        break;
    case PIX_FMT_BGR888:
        out_rgba[0] = (float)p[2];
        out_rgba[1] = (float)p[1];
        out_rgba[2] = (float)p[0];
        break;
    case PIX_FMT_ARGB8888:
        out_rgba[3] = (float)p[0];
        out_rgba[0] = (float)p[1];
        out_rgba[1] = (float)p[2];
        out_rgba[2] = (float)p[3];
        break;
    case PIX_FMT_ABGR8888:
        out_rgba[3] = (float)p[0];
        out_rgba[0] = (float)p[3];
        out_rgba[1] = (float)p[2];
        out_rgba[2] = (float)p[1];
        break;
    case PIX_FMT_RGBA8888:
        out_rgba[0] = (float)p[0];
        out_rgba[1] = (float)p[1];
        out_rgba[2] = (float)p[2];
        out_rgba[3] = (float)p[3];
        break;
    case PIX_FMT_BGRA8888:
        out_rgba[0] = (float)p[2];
        out_rgba[1] = (float)p[1];
        out_rgba[2] = (float)p[0];
        out_rgba[3] = (float)p[3];
        break;
    default:
        break;
    }
}

static inline s32_t fast_floor(float v)
{
    s32_t i = (s32_t)v;
    if ((float)i > v)
        i--;
    return i;
}

IPGUI_3D_HOT void texture_sample_level(const ipgui_texture3d_t *tex,
                                       float u, float v, float out_rgba[4])
{
    s32_t w = (s32_t)tex->width;
    s32_t h = (s32_t)tex->height;
    u32_t flags = tex->flags;
    s32_t fast_rgba = (tex->format == PIX_FMT_RGBA8888);

    if (flags & IPGUI_TEXTURE3D_BILINEAR) {
        float fx = u * (float)w - 0.5f;
        float fy = v * (float)h - 0.5f;
        s32_t x0 = fast_floor(fx);
        s32_t y0 = fast_floor(fy);
        float tx = fx - (float)x0;
        float ty = fy - (float)y0;
        s32_t wx0 = texture_wrap(x0, w, flags);
        s32_t wx1 = texture_wrap(x0 + 1, w, flags);
        s32_t wy0 = texture_wrap(y0, h, flags);
        s32_t wy1 = texture_wrap(y0 + 1, h, flags);
        float w00 = (1.0f - tx) * (1.0f - ty);
        float w10 = tx * (1.0f - ty);
        float w01 = (1.0f - tx) * ty;
        float w11 = tx * ty;

        if (fast_rgba) {
            const u8_t *p00 = tex->pixels + ((u32_t)wy0 * (u32_t)w + (u32_t)wx0) * 4;
            const u8_t *p10 = tex->pixels + ((u32_t)wy0 * (u32_t)w + (u32_t)wx1) * 4;
            const u8_t *p01 = tex->pixels + ((u32_t)wy1 * (u32_t)w + (u32_t)wx0) * 4;
            const u8_t *p11 = tex->pixels + ((u32_t)wy1 * (u32_t)w + (u32_t)wx1) * 4;
            out_rgba[0] = p00[0] * w00 + p10[0] * w10 + p01[0] * w01 + p11[0] * w11;
            out_rgba[1] = p00[1] * w00 + p10[1] * w10 + p01[1] * w01 + p11[1] * w11;
            out_rgba[2] = p00[2] * w00 + p10[2] * w10 + p01[2] * w01 + p11[2] * w11;
            out_rgba[3] = p00[3] * w00 + p10[3] * w10 + p01[3] * w01 + p11[3] * w11;
        } else {
            float c00[4], c10[4], c01[4], c11[4];
            s32_t c;

            texture_fetch_texel(tex, wx0, wy0, c00);
            texture_fetch_texel(tex, wx1, wy0, c10);
            texture_fetch_texel(tex, wx0, wy1, c01);
            texture_fetch_texel(tex, wx1, wy1, c11);
            for (c = 0; c < 4; c++) {
                out_rgba[c] = c00[c] * w00 + c10[c] * w10 +
                              c01[c] * w01 + c11[c] * w11;
            }
        }
    } else {
        s32_t x = texture_wrap(fast_floor(u * (float)w), w, flags);
        s32_t y = texture_wrap(fast_floor(v * (float)h), h, flags);

        if (fast_rgba) {
            const u8_t *p = tex->pixels + ((u32_t)y * (u32_t)w + (u32_t)x) * 4;
            out_rgba[0] = (float)p[0];
            out_rgba[1] = (float)p[1];
            out_rgba[2] = (float)p[2];
            out_rgba[3] = (float)p[3];
        } else {
            texture_fetch_texel(tex, x, y, out_rgba);
        }
    }
}

static u32_t texture_mip_count(const ipgui_texture3d_t *tex)
{
    u32_t n = 0;

    while (tex && tex->pixels && tex->width > 0 && tex->height > 0) {
        n++;
        tex = tex->next;
    }
    return n ? n : 1;
}

static const ipgui_texture3d_t *texture_mip_at(const ipgui_texture3d_t *tex,
                                               u32_t level)
{
    while (level > 0 && tex->next && tex->next->pixels &&
           tex->next->width > 0 && tex->next->height > 0) {
        tex = tex->next;
        level--;
    }
    return tex;
}

static void texture_sample_mip(const ipgui_texture3d_t *tex, float u, float v,
                               float lod, float out_rgba[4])
{
    u32_t max_level;
    float max_f;

    out_rgba[0] = out_rgba[1] = out_rgba[2] = out_rgba[3] = 255.0f;
    if (!tex || !tex->pixels || tex->width == 0 || tex->height == 0)
        return;

    if (!tex->next) {
        texture_sample_level(tex, u, v, out_rgba);
        return;
    }

    max_level = texture_mip_count(tex) - 1;
    max_f = (float)max_level;
    if (lod < 0.0f)
        lod = 0.0f;
    if (lod > max_f)
        lod = max_f;

    if ((tex->flags & IPGUI_TEXTURE3D_TRILINEAR) && max_level > 0 &&
        (tex->flags & IPGUI_TEXTURE3D_BILINEAR)) {
        float l0f = floorf(lod);
        u32_t l0 = (u32_t)l0f;
        u32_t l1 = (l0 < max_level) ? (l0 + 1) : max_level;
        float t = lod - l0f;
        float a[4], b[4];
        s32_t c;

        texture_sample_level(texture_mip_at(tex, l0), u, v, a);
        texture_sample_level(texture_mip_at(tex, l1), u, v, b);
        for (c = 0; c < 4; c++)
            out_rgba[c] = a[c] * (1.0f - t) + b[c] * t;
    } else {
        u32_t level = (u32_t)(lod + 0.5f);
        if (level > max_level)
            level = max_level;
        texture_sample_level(texture_mip_at(tex, level), u, v, out_rgba);
    }
}

/* ---------------- 光照 ---------------- */

/* 快速平方根倒数：光照的归一化/衰减每像素频繁调用，避免 libm sqrtf 函数开销 */
static inline float fast_rsqrt(float x)
{
    union { float f; u32_t i; } u;
    float y;

    if (x <= 1.0e-12f)
        return 0.0f;
    u.f = x;
    u.i = 0x5f3759dfu - (u.i >> 1);
    y = u.f;
    y = y * (1.5f - 0.5f * x * y * y);
    y = y * (1.5f - 0.5f * x * y * y);
    return y;
}

static float clamp_255(float v)
{
    if (v < 0.0f)
        return 0.0f;
    if (v > 255.0f)
        return 255.0f;
    return v;
}

__IPGUI_API__ s32_t ipgui_texture3d_sample(const ipgui_texture3d_t *tex,
                                           float u, float v, float lod,
                                           ipgui_color_t *out)
{
    float c[4];

    if (!tex || !tex->pixels || tex->width == 0 || tex->height == 0)
        return 0;

    texture_sample_mip(tex, u, v, lod, c);
    if (out) {
        out->r = (u8_t)clamp_255(c[0]);
        out->g = (u8_t)clamp_255(c[1]);
        out->b = (u8_t)clamp_255(c[2]);
        out->a = (u8_t)clamp_255(c[3]);
    }
    return 1;
}

/* 每帧/每个网格预计算的光照缓存：避免逐像素规范化光源方向和 powf */
typedef struct {
    ipgui_light3d_type_t type;
    ipgui_v3_t   pos_dir;  /* 方向光：单位方向；点光源：世界位置 */
    float        lr, lg, lb; /* color/255 * intensity */
    float        sr, sg, sb; /* 预乘高光强度 */
    float        range, range_sq;
} cached_light_t;

typedef struct {
    float          ar, ag, ab;
    ipgui_v3_t     eye;
    u32_t          light_count;
    u32_t          has_spec;
    cached_light_t lights[IPGUI_3D_MAX_LIGHTS];
    float          spec_lut[256];
} light_state_t;

static void build_light_state(light_state_t *ls,
                              const ipgui_render3d_t *r,
                              const ipgui_material3d_t *mat)
{
    float strength = mat->specular_strength;
    float shininess = mat->shininess > 1.0f ? mat->shininess : 1.0f;
    u32_t i, n = 0;

    ls->ar = (float)r->ambient.r / 255.0f;
    ls->ag = (float)r->ambient.g / 255.0f;
    ls->ab = (float)r->ambient.b / 255.0f;
    ls->eye = r->camera_pos;
    ls->has_spec = 0;

    if (strength > 0.0f &&
        (mat->specular.r != 0 || mat->specular.g != 0 || mat->specular.b != 0)) {
        for (i = 0; i < 256; i++) {
            float x = ((float)i + 0.5f) / 256.0f;
            ls->spec_lut[i] = powf(x, shininess);
        }
    } else {
        strength = 0.0f;
    }

    for (i = 0; i < r->light_count && i < IPGUI_3D_MAX_LIGHTS; i++) {
        const ipgui_light3d_t *light = &r->lights[i];
        cached_light_t *cl = &ls->lights[n];
        float intensity = light->intensity;
        float cr, cg, cb;

        if (intensity <= 0.0f)
            continue;
        if (light->color.r == 0 && light->color.g == 0 && light->color.b == 0)
            continue;

        cl->type = light->type;
        cr = (float)light->color.r / 255.0f;
        cg = (float)light->color.g / 255.0f;
        cb = (float)light->color.b / 255.0f;
        cl->lr = cr * intensity;
        cl->lg = cg * intensity;
        cl->lb = cb * intensity;

        if (strength > 0.0f) {
            cl->sr = (float)mat->specular.r * cr * intensity * strength;
            cl->sg = (float)mat->specular.g * cg * intensity * strength;
            cl->sb = (float)mat->specular.b * cb * intensity * strength;
            if (cl->sr > 0.0f || cl->sg > 0.0f || cl->sb > 0.0f)
                ls->has_spec = 1;
        } else {
            cl->sr = cl->sg = cl->sb = 0.0f;
        }

        if (light->type == IPGUI_LIGHT3D_POINT) {
            cl->pos_dir = light->position;
            cl->range = light->range;
            cl->range_sq = light->range * light->range;
        } else {
            ipgui_v3_t d = ipgui_v3_normalize(light->position);
            if (ipgui_v3_dot(d, d) <= 1.0e-12f)
                d = ipgui_v3_make(0.0f, 0.0f, 1.0f);
            cl->pos_dir = d;
            cl->range = 0.0f;
            cl->range_sq = 0.0f;
        }
        n++;
    }
    ls->light_count = n;
}

/* 输入 normal 已由调用方归一化，避免逐像素重复开方 */
IPGUI_3D_HOT void eval_lights(const light_state_t *ls,
                              ipgui_v3_t world_pos,
                              ipgui_v3_t normal,
                              float base_r, float base_g, float base_b,
                              float *out_r, float *out_g, float *out_b)
{
    float n_x = normal.x, n_y = normal.y, n_z = normal.z;
    ipgui_v3_t view;
    float lr = 0.0f, lg = 0.0f, lb = 0.0f;
    float sr = 0.0f, sg = 0.0f, sb = 0.0f;
    u32_t i;

    if (ls->has_spec) {
        float vx = ls->eye.x - world_pos.x;
        float vy = ls->eye.y - world_pos.y;
        float vz = ls->eye.z - world_pos.z;
        float inv = fast_rsqrt(vx * vx + vy * vy + vz * vz);
        view = ipgui_v3_make(vx * inv, vy * inv, vz * inv);
    } else {
        view = ipgui_v3_make(0.0f, 0.0f, 1.0f);
    }

    for (i = 0; i < ls->light_count; i++) {
        const cached_light_t *light = &ls->lights[i];
        float lx, ly, lz, att, ndl;

        if (light->type == IPGUI_LIGHT3D_POINT) {
            float dx = light->pos_dir.x - world_pos.x;
            float dy = light->pos_dir.y - world_pos.y;
            float dz = light->pos_dir.z - world_pos.z;
            float d2 = dx * dx + dy * dy + dz * dz;
            float inv, dist;

            if (light->range > 0.0f && d2 >= light->range_sq)
                continue;
            if (d2 > 1.0e-12f) {
                inv = fast_rsqrt(d2);
                lx = dx * inv; ly = dy * inv; lz = dz * inv;
                dist = d2 * inv;
            } else {
                lx = 0.0f; ly = 0.0f; lz = 1.0f;
                dist = 0.0f;
            }
            if (light->range > 0.0f) {
                att = 1.0f - dist / light->range;
                att *= att;
            } else {
                att = 1.0f;
            }
        } else {
            lx = light->pos_dir.x;
            ly = light->pos_dir.y;
            lz = light->pos_dir.z;
            att = 1.0f;
        }

        ndl = n_x * lx + n_y * ly + n_z * lz;
        if (ndl <= 0.0f)
            continue;

        lr += light->lr * att * ndl;
        lg += light->lg * att * ndl;
        lb += light->lb * att * ndl;

        if (ls->has_spec && (light->sr > 0.0f || light->sg > 0.0f ||
                             light->sb > 0.0f)) {
            float hx = lx + view.x;
            float hy = ly + view.y;
            float hz = lz + view.z;
            float hlen = hx * hx + hy * hy + hz * hz;
            if (hlen > 1.0e-12f) {
                float inv = fast_rsqrt(hlen);
                float ndh = (n_x * hx + n_y * hy + n_z * hz) * inv;
                if (ndh > 0.0f) {
                    u32_t idx = (u32_t)(ndh * 255.0f + 0.5f);
                    float p;
                    if (idx > 255u) idx = 255u;
                    p = ls->spec_lut[idx] * att;
                    sr += light->sr * p;
                    sg += light->sg * p;
                    sb += light->sb * p;
                }
            }
        }
    }

    *out_r = clamp_255(base_r * (ls->ar + lr) + sr);
    *out_g = clamp_255(base_g * (ls->ag + lg) + sg);
    *out_b = clamp_255(base_b * (ls->ab + lb) + sb);
}

/* ---------------- 顶点阶段 ---------------- */

typedef struct {
    float x, y, z, w;
    float u, v;
    float r, g, b, a;
    float wx, wy, wz; /* world position */
    float nx, ny, nz; /* world normal */
} clip_vertex_t;

typedef struct {
    s32_t x, y;          /* 1/16 像素定点屏幕坐标 */
    float z;             /* NDC 深度映射到 [0,1] */
    float inv_w;
    float u_w, v_w;      /* u/w, v/w 用于透视校正 */
    float wx_w, wy_w, wz_w;
    float nx_w, ny_w, nz_w;
    float u, v;          /* 屏幕空间 UV，用于 mipmap LOD 估算 */
    float r, g, b, a;    /* 顶点色 0..255 */
} screen_vertex_t;

static void mat4_normal_matrix(const ipgui_mat4_t *model, ipgui_mat4_t *out)
{
    float a00 = model->m[0][0], a01 = model->m[0][1], a02 = model->m[0][2];
    float a10 = model->m[1][0], a11 = model->m[1][1], a12 = model->m[1][2];
    float a20 = model->m[2][0], a21 = model->m[2][1], a22 = model->m[2][2];
    float c00 = a11 * a22 - a12 * a21;
    float c01 = -(a10 * a22 - a12 * a20);
    float c02 = a10 * a21 - a11 * a20;
    float c10 = -(a01 * a22 - a02 * a21);
    float c11 = a00 * a22 - a02 * a20;
    float c12 = -(a00 * a21 - a01 * a20);
    float c20 = a01 * a12 - a02 * a11;
    float c21 = -(a00 * a12 - a02 * a10);
    float c22 = a00 * a11 - a01 * a10;
    float det = a00 * c00 + a01 * c01 + a02 * c02;
    float inv_det;

    *out = ipgui_mat4_identity();
    if (fabsf(det) <= 1.0e-8f) {
        out->m[0][0] = a00; out->m[0][1] = a01; out->m[0][2] = a02;
        out->m[1][0] = a10; out->m[1][1] = a11; out->m[1][2] = a12;
        out->m[2][0] = a20; out->m[2][1] = a21; out->m[2][2] = a22;
        return;
    }

    inv_det = 1.0f / det;
    out->m[0][0] = c00 * inv_det; out->m[0][1] = c01 * inv_det; out->m[0][2] = c02 * inv_det;
    out->m[1][0] = c10 * inv_det; out->m[1][1] = c11 * inv_det; out->m[1][2] = c12 * inv_det;
    out->m[2][0] = c20 * inv_det; out->m[2][1] = c21 * inv_det; out->m[2][2] = c22 * inv_det;
}

static void shade_vertex(const light_state_t *ls,
                         const ipgui_mesh3d_t *mesh,
                         const ipgui_material3d_t *mat,
                         const ipgui_mat4_t *vp,
                         const ipgui_mat4_t *model,
                         const ipgui_mat4_t *normal_mat,
                         const ipgui_vertex3d_t *vin,
                         clip_vertex_t *out)
{
    ipgui_v4_t world;
    ipgui_v4_t clip;
    ipgui_v3_t wpos, wnormal;
    float cr, cg, cb, ca;

    world.x = vin->pos.x;
    world.y = vin->pos.y;
    world.z = vin->pos.z;
    world.w = 1.0f;
    world = ipgui_mat4_mul_v4(model, &world);
    clip = ipgui_mat4_mul_v4(vp, &world);

    wpos = ipgui_v3_make(world.x, world.y, world.z);
    wnormal = ipgui_v3_normalize(
        ipgui_mat4_transform_dir(normal_mat, vin->normal));
    if (ipgui_v3_dot(wnormal, wnormal) <= 1.0e-12f)
        wnormal = ipgui_v3_make(0.0f, 0.0f, 1.0f);

    out->x = clip.x;
    out->y = clip.y;
    out->z = clip.z;
    out->w = clip.w;
    out->u = vin->uv.x * mat->uv_scale.x + mat->uv_offset.x;
    out->v = vin->uv.y * mat->uv_scale.y + mat->uv_offset.y;
    out->wx = wpos.x;
    out->wy = wpos.y;
    out->wz = wpos.z;
    out->nx = wnormal.x;
    out->ny = wnormal.y;
    out->nz = wnormal.z;

    cr = (float)vin->color.r;
    cg = (float)vin->color.g;
    cb = (float)vin->color.b;
    ca = (float)vin->color.a;

    if (mat->fragment || (mesh->flags & IPGUI_MESH3D_PIXEL_LIGHTING)) {
        /* 逐像素光照/自定义 shader：顶点阶段只传原始顶点色 */
    } else {
        float alb_r = cr * (float)mat->diffuse.r / 255.0f;
        float alb_g = cg * (float)mat->diffuse.g / 255.0f;
        float alb_b = cb * (float)mat->diffuse.b / 255.0f;

        if (mesh->flags & IPGUI_MESH3D_LIGHTING) {
            eval_lights(ls, wpos, wnormal, alb_r, alb_g, alb_b,
                        &cr, &cg, &cb);
        } else {
            cr = alb_r;
            cg = alb_g;
            cb = alb_b;
        }
    }

    out->r = cr;
    out->g = cg;
    out->b = cb;
    out->a = ca;
}

/* ---------------- clip 空间裁剪 ---------------- */

static float clip_plane_dist(const clip_vertex_t *v, s32_t plane)
{
    switch (plane) {
    case 0: return v->x + v->w; /* left */
    case 1: return v->w - v->x; /* right */
    case 2: return v->y + v->w; /* bottom */
    case 3: return v->w - v->y; /* top */
    case 4: return v->z + v->w; /* near */
    default: return v->w - v->z; /* far */
    }
}

static clip_vertex_t clip_vertex_lerp(const clip_vertex_t *a,
                                      const clip_vertex_t *b,
                                      float t)
{
    clip_vertex_t o;

    o.x = a->x + (b->x - a->x) * t;
    o.y = a->y + (b->y - a->y) * t;
    o.z = a->z + (b->z - a->z) * t;
    o.w = a->w + (b->w - a->w) * t;
    o.u = a->u + (b->u - a->u) * t;
    o.v = a->v + (b->v - a->v) * t;
    o.r = a->r + (b->r - a->r) * t;
    o.g = a->g + (b->g - a->g) * t;
    o.b = a->b + (b->b - a->b) * t;
    o.a = a->a + (b->a - a->a) * t;
    o.wx = a->wx + (b->wx - a->wx) * t;
    o.wy = a->wy + (b->wy - a->wy) * t;
    o.wz = a->wz + (b->wz - a->wz) * t;
    o.nx = a->nx + (b->nx - a->nx) * t;
    o.ny = a->ny + (b->ny - a->ny) * t;
    o.nz = a->nz + (b->nz - a->nz) * t;
    return o;
}

static s32_t clip_against_plane(const clip_vertex_t *in, s32_t in_count,
                                clip_vertex_t *out, s32_t max_count,
                                s32_t plane)
{
    clip_vertex_t prev, cur;
    float dprev, dcur;
    s32_t i, out_count = 0;

    if (in_count <= 0)
        return 0;

    prev = in[in_count - 1];
    dprev = clip_plane_dist(&prev, plane);

    for (i = 0; i < in_count; i++) {
        cur = in[i];
        dcur = clip_plane_dist(&cur, plane);

        if ((dprev >= 0.0f) != (dcur >= 0.0f)) {
            float denom = dprev - dcur;
            float t = (fabsf(denom) > 1.0e-12f) ? (dprev / denom) : 0.0f;

            if (out_count >= max_count)
                return 0;
            out[out_count++] = clip_vertex_lerp(&prev, &cur, t);
        }
        if (dcur >= 0.0f) {
            if (out_count >= max_count)
                return 0;
            out[out_count++] = cur;
        }
        prev = cur;
        dprev = dcur;
    }
    return out_count;
}

static s32_t clip_vertex_inside_all(const clip_vertex_t *v)
{
    s32_t plane;

    for (plane = 0; plane < 6; plane++) {
        if (clip_plane_dist(v, plane) < 0.0f)
            return 0;
    }
    return 1;
}

/* ---------------- 投影 ---------------- */

static s32_t float_to_subpixel(float v)
{
    return (s32_t)(v * 16.0f + (v >= 0.0f ? 0.5f : -0.5f));
}

static s32_t project_vertex(const ipgui_render3d_t *r,
                            const clip_vertex_t *c,
                            screen_vertex_t *out)
{
    float inv_w, ndc_x, ndc_y, ndc_z, vp_w, vp_h, sx, sy;

    if (c->w <= 1.0e-6f)
        return 0;

    inv_w = 1.0f / c->w;
    ndc_x = c->x * inv_w;
    ndc_y = c->y * inv_w;
    ndc_z = c->z * inv_w;

    vp_w = (float)(r->viewport.end.x - r->viewport.start.x + 1);
    vp_h = (float)(r->viewport.end.y - r->viewport.start.y + 1);
    if (vp_w <= 0.0f || vp_h <= 0.0f)
        return 0;

    sx = (float)r->viewport.start.x + (ndc_x * 0.5f + 0.5f) * vp_w;
    sy = (float)r->viewport.start.y + (0.5f - ndc_y * 0.5f) * vp_h;

    out->x = float_to_subpixel(sx);
    out->y = float_to_subpixel(sy);
    out->z = ndc_z * 0.5f + 0.5f;
    if (out->z < 0.0f) out->z = 0.0f;
    if (out->z > 1.0f) out->z = 1.0f;
    out->inv_w = inv_w;
    out->u_w = c->u * inv_w;
    out->v_w = c->v * inv_w;
    out->wx_w = c->wx * inv_w;
    out->wy_w = c->wy * inv_w;
    out->wz_w = c->wz * inv_w;
    out->nx_w = c->nx * inv_w;
    out->ny_w = c->ny * inv_w;
    out->nz_w = c->nz * inv_w;
    out->u = c->u;
    out->v = c->v;
    out->r = c->r;
    out->g = c->g;
    out->b = c->b;
    out->a = c->a;
    return 1;
}

/* ---------------- 光栅化 ---------------- */

#define IPGUI_3D_TEX_MIPS_MAX 16

typedef struct {
    const ipgui_texture3d_t *levels[IPGUI_3D_TEX_MIPS_MAX];
    u32_t                    level_count;
} tex_cache_t;

typedef struct {
    const ipgui_render3d_t  *r;
    const ipgui_mesh3d_t    *mesh;
    const ipgui_material3d_t *mat;
    premult_blend_func_t     blend;
    ipgui_depth3d_t         *depth;
    ipgui_aabb_t             bounds;
    float                    opacity;
    u32_t                    flags;
    s32_t                    use_texture;
    const light_state_t     *light_state;
    tex_cache_t              tex;
} raster_ctx_t;

static s64_t edge_value(const screen_vertex_t *a, const screen_vertex_t *b,
                        s32_t px, s32_t py)
{
    return (s64_t)(b->x - a->x) * (py - a->y) -
           (s64_t)(b->y - a->y) * (px - a->x);
}

static s32_t is_top_left(const screen_vertex_t *a, const screen_vertex_t *b)
{
    return (b->y < a->y) || (b->y == a->y && b->x > a->x);
}

static s32_t floor_div16(s32_t v)
{
    if (v >= 0)
        return v / 16;
    return -((-v + 15) / 16);
}

static float triangle_lod(const screen_vertex_t *v0,
                          const screen_vertex_t *v1,
                          const screen_vertex_t *v2,
                          s64_t area_subpx,
                          const ipgui_texture3d_t *tex,
                          float bias)
{
    float duv_area;
    float px_area;
    float density;
    float lod = 0.0f;

    duv_area = fabsf((v1->u - v0->u) * (v2->v - v0->v) -
                     (v2->u - v0->u) * (v1->v - v0->v));
    px_area = (float)area_subpx / 256.0f;
    if (px_area > 1.0e-8f && duv_area > 1.0e-8f) {
        density = sqrtf(duv_area / px_area) * (float)tex->width;
        if (density > 1.0f)
            lod = log2f(density);
    }
    lod += bias;
    if (lod < 0.0f)
        lod = 0.0f;
    return lod;
}

static s32_t rasterize_triangle(raster_ctx_t *ctx,
                                const screen_vertex_t *a,
                                const screen_vertex_t *b,
                                const screen_vertex_t *c)
{
    screen_vertex_t v0 = *a, v1 = *b, v2 = *c;
    s64_t area;
    s64_t e0_row, e1_row, e2_row;
    s64_t e0_dx, e1_dx, e2_dx;
    s64_t e0_dy, e1_dy, e2_dy;
    s32_t tl0, tl1, tl2;
    s32_t min_sx, max_sx, min_sy, max_sy;
    s32_t x0, x1, y0, y1, ix, iy;
    s32_t px0, py0;
    float inv_area;
    float lod = 0.0f;
    const ipgui_texture3d_t *tex0 = (const ipgui_texture3d_t *)0;
    const ipgui_texture3d_t *tex1 = (const ipgui_texture3d_t *)0;
    float tex_blend = 0.0f;
    s32_t persp_world;
    s32_t persp_color;
    s32_t need_iw;
    s32_t flat_color = 0;
    s32_t flat_normal = 0;
    float fnx = 0.0f, fny = 0.0f, fnz = 1.0f;
    const ipgui_surf_t *surf = ctx->r->surf;

    area = edge_value(&v0, &v1, v2.x, v2.y);
    if (area == 0)
        return 0;

    /* 正面：NDC 中 CCW 在屏幕 y 向下坐标系中表现为负面积 */
    if (ctx->flags & IPGUI_MESH3D_CULL_BACK) {
        screen_vertex_t tmp;
        if (area > 0)
            return 0;
        tmp = v1; v1 = v2; v2 = tmp;
        area = -area;
    } else if (area < 0) {
        screen_vertex_t tmp = v1;
        v1 = v2;
        v2 = tmp;
        area = -area;
    }

    min_sx = v0.x < v1.x ? (v0.x < v2.x ? v0.x : v2.x) : (v1.x < v2.x ? v1.x : v2.x);
    max_sx = v0.x > v1.x ? (v0.x > v2.x ? v0.x : v2.x) : (v1.x > v2.x ? v1.x : v2.x);
    min_sy = v0.y < v1.y ? (v0.y < v2.y ? v0.y : v2.y) : (v1.y < v2.y ? v1.y : v2.y);
    max_sy = v0.y > v1.y ? (v0.y > v2.y ? v0.y : v2.y) : (v1.y > v2.y ? v1.y : v2.y);

    x0 = floor_div16(min_sx) - 1;
    x1 = floor_div16(max_sx) + 1;
    y0 = floor_div16(min_sy) - 1;
    y1 = floor_div16(max_sy) + 1;

    if (x0 < ctx->bounds.start.x) x0 = ctx->bounds.start.x;
    if (y0 < ctx->bounds.start.y) y0 = ctx->bounds.start.y;
    if (x1 > ctx->bounds.end.x) x1 = ctx->bounds.end.x;
    if (y1 > ctx->bounds.end.y) y1 = ctx->bounds.end.y;
    if (x0 > x1 || y0 > y1)
        return 0;

    tl0 = is_top_left(&v1, &v2);
    tl1 = is_top_left(&v2, &v0);
    tl2 = is_top_left(&v0, &v1);

    px0 = x0 * 16 + 8;
    py0 = y0 * 16 + 8;

    e0_row = edge_value(&v1, &v2, px0, py0);
    e1_row = edge_value(&v2, &v0, px0, py0);
    e2_row = edge_value(&v0, &v1, px0, py0);

    e0_dx = (s64_t)(v1.y - v2.y) * 16;
    e1_dx = (s64_t)(v2.y - v0.y) * 16;
    e2_dx = (s64_t)(v0.y - v1.y) * 16;
    e0_dy = (s64_t)(v2.x - v1.x) * 16;
    e1_dy = (s64_t)(v0.x - v2.x) * 16;
    e2_dy = (s64_t)(v1.x - v0.x) * 16;

    inv_area = 1.0f / (float)area;

    persp_world = ((ctx->flags & IPGUI_MESH3D_PIXEL_LIGHTING) != 0) ||
                  (ctx->mat->fragment != (ipgui_fragment_shader3d_fn)0);
    persp_color = persp_world ||
                  ((ctx->flags & IPGUI_MESH3D_PERSPECTIVE_COLOR) != 0);
    need_iw = persp_world || persp_color || (ctx->use_texture != 0);

    if (ctx->use_texture && ctx->tex.level_count > 0) {
        u32_t max_level = ctx->tex.level_count - 1;
        u32_t base_flags = ctx->tex.levels[0]->flags;

        lod = triangle_lod(&v0, &v1, &v2, area, ctx->tex.levels[0],
                           ctx->mat->lod_bias);
        if (lod > (float)max_level)
            lod = (float)max_level;

        if ((base_flags & (IPGUI_TEXTURE3D_BILINEAR | IPGUI_TEXTURE3D_TRILINEAR)) ==
            (IPGUI_TEXTURE3D_BILINEAR | IPGUI_TEXTURE3D_TRILINEAR) && max_level > 0) {
            u32_t l0 = (u32_t)fast_floor(lod);
            float t = lod - (float)l0;
            if (l0 > max_level)
                l0 = max_level;
            if (t < 0.02f) {
                tex0 = ctx->tex.levels[l0];
            } else if (t > 0.98f) {
                tex0 = ctx->tex.levels[l0 < max_level ? l0 + 1 : max_level];
            } else {
                tex0 = ctx->tex.levels[l0];
                tex1 = ctx->tex.levels[l0 < max_level ? l0 + 1 : max_level];
                tex_blend = t;
            }
        } else {
            u32_t lv = (u32_t)(lod + 0.5f);
            if (lv > max_level)
                lv = max_level;
            tex0 = ctx->tex.levels[lv];
        }
    }

    flat_color = (v0.r == v1.r && v0.r == v2.r &&
                  v0.g == v1.g && v0.g == v2.g &&
                  v0.b == v1.b && v0.b == v2.b &&
                  v0.a == v1.a && v0.a == v2.a) ? 1 : 0;

    if (persp_world) {
        float k0 = 1.0f / v0.inv_w;
        float k1 = 1.0f / v1.inv_w;
        float k2 = 1.0f / v2.inv_w;
        float n0x = v0.nx_w * k0, n0y = v0.ny_w * k0, n0z = v0.nz_w * k0;
        float n1x = v1.nx_w * k1, n1y = v1.ny_w * k1, n1z = v1.nz_w * k1;
        float n2x = v2.nx_w * k2, n2y = v2.ny_w * k2, n2z = v2.nz_w * k2;

        if (fabsf(n0x - n1x) <= 1.0e-4f && fabsf(n0x - n2x) <= 1.0e-4f &&
            fabsf(n0y - n1y) <= 1.0e-4f && fabsf(n0y - n2y) <= 1.0e-4f &&
            fabsf(n0z - n1z) <= 1.0e-4f && fabsf(n0z - n2z) <= 1.0e-4f) {
            float inv = fast_rsqrt(n0x * n0x + n0y * n0y + n0z * n0z);
            if (inv > 0.0f) {
                fnx = n0x * inv;
                fny = n0y * inv;
                fnz = n0z * inv;
            } else {
                fnx = 0.0f; fny = 0.0f; fnz = 1.0f;
            }
            flat_normal = 1;
        }
    }

    for (iy = y0; iy <= y1; iy++) {
        s64_t e0 = e0_row;
        s64_t e1 = e1_row;
        s64_t e2 = e2_row;

        for (ix = x0; ix <= x1; ix++) {
            float w0, w1, w2;
            float z, iw = 1.0f, inv = 1.0f;
            float cr, cg, cb, ca;
            float wx = 0.0f, wy = 0.0f, wz = 0.0f;
            float nx = 0.0f, ny = 0.0f, nz = 1.0f;
            float u = 0.0f, v = 0.0f;
            u16_t dz;
            u16_t *dptr = (u16_t *)0;

            if (!((e0 > 0 || (e0 == 0 && tl0)) &&
                  (e1 > 0 || (e1 == 0 && tl1)) &&
                  (e2 > 0 || (e2 == 0 && tl2))))
                goto next_pixel;

            w0 = (float)e0 * inv_area;
            w1 = (float)e1 * inv_area;
            w2 = (float)e2 * inv_area;
            z = w0 * v0.z + w1 * v1.z + w2 * v2.z;
            if (z < 0.0f) z = 0.0f;
            if (z > 1.0f) z = 1.0f;
            dz = (u16_t)(z * 65535.0f + 0.5f);

            if (ctx->depth) {
                s32_t dx = ix - surf->surf.start.x;
                s32_t dy = iy - surf->surf.start.y;
                dptr = &ctx->depth->buf[(u32_t)dy * (u32_t)ctx->depth->width +
                                        (u32_t)dx];
                if ((ctx->flags & IPGUI_MESH3D_DEPTH_TEST) && dz >= *dptr)
                    goto next_pixel;
            }

            if (need_iw) {
                iw = w0 * v0.inv_w + w1 * v1.inv_w + w2 * v2.inv_w;
                if (iw <= 1.0e-12f)
                    goto next_pixel;
                inv = 1.0f / iw;
            }

            if (flat_color) {
                cr = v0.r; cg = v0.g; cb = v0.b; ca = v0.a;
            } else if (persp_color) {
                cr = (w0 * v0.r * v0.inv_w + w1 * v1.r * v1.inv_w +
                      w2 * v2.r * v2.inv_w) * inv;
                cg = (w0 * v0.g * v0.inv_w + w1 * v1.g * v1.inv_w +
                      w2 * v2.g * v2.inv_w) * inv;
                cb = (w0 * v0.b * v0.inv_w + w1 * v1.b * v1.inv_w +
                      w2 * v2.b * v2.inv_w) * inv;
                ca = (w0 * v0.a * v0.inv_w + w1 * v1.a * v1.inv_w +
                      w2 * v2.a * v2.inv_w) * inv;
            } else {
                cr = w0 * v0.r + w1 * v1.r + w2 * v2.r;
                cg = w0 * v0.g + w1 * v1.g + w2 * v2.g;
                cb = w0 * v0.b + w1 * v1.b + w2 * v2.b;
                ca = w0 * v0.a + w1 * v1.a + w2 * v2.a;
            }

            if (persp_world) {
                wx = (w0 * v0.wx_w + w1 * v1.wx_w + w2 * v2.wx_w) * inv;
                wy = (w0 * v0.wy_w + w1 * v1.wy_w + w2 * v2.wy_w) * inv;
                wz = (w0 * v0.wz_w + w1 * v1.wz_w + w2 * v2.wz_w) * inv;
                if (flat_normal) {
                    nx = fnx; ny = fny; nz = fnz;
                } else {
                    float inv_n;
                    nx = (w0 * v0.nx_w + w1 * v1.nx_w + w2 * v2.nx_w) * inv;
                    ny = (w0 * v0.ny_w + w1 * v1.ny_w + w2 * v2.ny_w) * inv;
                    nz = (w0 * v0.nz_w + w1 * v1.nz_w + w2 * v2.nz_w) * inv;
                    inv_n = fast_rsqrt(nx * nx + ny * ny + nz * nz);
                    if (inv_n > 0.0f) {
                        nx *= inv_n; ny *= inv_n; nz *= inv_n;
                    } else {
                        nx = 0.0f; ny = 0.0f; nz = 1.0f;
                    }
                }
            }

            if (persp_world || ctx->use_texture) {
                u = (w0 * v0.u_w + w1 * v1.u_w + w2 * v2.u_w) * inv;
                v = (w0 * v0.v_w + w1 * v1.v_w + w2 * v2.v_w) * inv;
            }

            if (ctx->mat->fragment) {
                ipgui_fragment3d_t frag;
                ipgui_color_t oc;

                frag.world_pos = ipgui_v3_make(wx, wy, wz);
                frag.world_normal = ipgui_v3_make(nx, ny, nz);
                frag.uv = ipgui_v2_make(u, v);
                frag.color.r = (u8_t)clamp_255(cr);
                frag.color.g = (u8_t)clamp_255(cg);
                frag.color.b = (u8_t)clamp_255(cb);
                frag.color.a = (u8_t)clamp_255(ca);
                frag.depth = z;
                oc = color_make(0, 0, 0, 0);
                if (!ctx->mat->fragment(ctx->r, ctx->mat, &frag, &oc))
                    goto next_pixel;
                cr = (float)oc.r;
                cg = (float)oc.g;
                cb = (float)oc.b;
                ca = (float)oc.a;
            } else {
                float fr = cr, fg = cg, fb = cb, fa = ca;

                if (ctx->flags & IPGUI_MESH3D_PIXEL_LIGHTING) {
                    float alb_r = cr * (float)ctx->mat->diffuse.r / 255.0f;
                    float alb_g = cg * (float)ctx->mat->diffuse.g / 255.0f;
                    float alb_b = cb * (float)ctx->mat->diffuse.b / 255.0f;
                    ipgui_v3_t wpos = ipgui_v3_make(wx, wy, wz);
                    ipgui_v3_t wn = ipgui_v3_make(nx, ny, nz);
                    eval_lights(ctx->light_state, wpos, wn,
                                alb_r, alb_g, alb_b, &fr, &fg, &fb);
                }

                if (tex0) {
                    float tex[4];
                    if (tex1) {
                        float a[4], b[4];
                        s32_t c;
                        texture_sample_level(tex0, u, v, a);
                        texture_sample_level(tex1, u, v, b);
                        for (c = 0; c < 4; c++)
                            tex[c] = a[c] * (1.0f - tex_blend) + b[c] * tex_blend;
                    } else {
                        texture_sample_level(tex0, u, v, tex);
                    }
                    fr = fr * tex[0] / 255.0f;
                    fg = fg * tex[1] / 255.0f;
                    fb = fb * tex[2] / 255.0f;
                    fa = fa * tex[3] / 255.0f;
                }

                fr = clamp_255(fr + (float)ctx->mat->emissive.r);
                fg = clamp_255(fg + (float)ctx->mat->emissive.g);
                fb = clamp_255(fb + (float)ctx->mat->emissive.b);
                cr = fr;
                cg = fg;
                cb = fb;
                ca = fa;
            }

            if (ctx->r->flags & IPGUI_RENDER3D_FOG) {
                float span = ctx->r->fog_end - ctx->r->fog_start;
                if (span > 1.0e-8f) {
                    float ff = (z - ctx->r->fog_start) / span;
                    if (ff < 0.0f) ff = 0.0f;
                    if (ff > 1.0f) ff = 1.0f;
                    cr = cr * (1.0f - ff) + (float)ctx->r->fog_color.r * ff;
                    cg = cg * (1.0f - ff) + (float)ctx->r->fog_color.g * ff;
                    cb = cb * (1.0f - ff) + (float)ctx->r->fog_color.b * ff;
                }
            }

            cr = clamp_255(cr);
            cg = clamp_255(cg);
            cb = clamp_255(cb);
            ca = clamp_255(ca * ctx->opacity);

            if (ca <= 0.0f)
                goto next_pixel;

            if (ctx->depth && (ctx->flags & IPGUI_MESH3D_DEPTH_WRITE))
                *dptr = dz;

            {
                u32_t ur = (u32_t)(cr + 0.5f);
                u32_t ug = (u32_t)(cg + 0.5f);
                u32_t ub = (u32_t)(cb + 0.5f);
                u32_t ua = (u32_t)(ca + 0.5f);
                ipgui_color_t color;
                u8_t *pixel;

                if (ua >= 255u) {
                    color.r = (u8_t)ur;
                    color.g = (u8_t)ug;
                    color.b = (u8_t)ub;
                    color.a = 255;
                } else {
                    color.r = (u8_t)((ur * ua + 128u) >> 8);
                    color.g = (u8_t)((ug * ua + 128u) >> 8);
                    color.b = (u8_t)((ub * ua + 128u) >> 8);
                    color.a = (u8_t)ua;
                }

                pixel = surf->color +
                        (u32_t)(iy - surf->surf.start.y) * surf->stride +
                        (u32_t)(ix - surf->surf.start.x) * surf->pix_size;
                ctx->blend(color, pixel, IPGUI_BLEND_NORMAL);
            }

        next_pixel:
            e0 += e0_dx;
            e1 += e1_dx;
            e2 += e2_dx;
        }

        e0_row += e0_dy;
        e1_row += e1_dy;
        e2_row += e2_dy;
    }

    return 1;
}

/* ---------------- 材质 / 网格绘制 ---------------- */

__IPGUI_API__ ipgui_material3d_t ipgui_material3d_default(void)
{
    ipgui_material3d_t m;

    m.diffuse = color_make(255, 255, 255, 255);
    m.specular = color_make(0, 0, 0, 255);
    m.emissive = color_make(0, 0, 0, 255);
    m.shininess = 32.0f;
    m.specular_strength = 0.0f;
    m.lod_bias = 0.0f;
    m.uv_scale = ipgui_v2_make(1.0f, 1.0f);
    m.uv_offset = ipgui_v2_make(0.0f, 0.0f);
    m.texture = (const ipgui_texture3d_t *)0;
    m.fragment = (ipgui_fragment_shader3d_fn)0;
    m.user_data = (void *)0;
    return m;
}

__IPGUI_API__ u32_t ipgui_render3d_draw_mesh_ex(ipgui_render3d_t *r,
                                                const ipgui_mesh3d_t *mesh,
                                                const ipgui_mat4_t *model,
                                                const ipgui_material3d_t *material)
{
    ipgui_material3d_t default_mat;
    const ipgui_material3d_t *mat;
    ipgui_mat4_t model_mat;
    ipgui_mat4_t vp;
    ipgui_mat4_t normal_mat;
    ipgui_depth3d_t *depth = (ipgui_depth3d_t *)0;
    ipgui_aabb_t bounds;
    ipgui_coord_t sw, sh;
    premult_blend_func_t blend;
    u32_t index_count, i;
    u32_t drawn = 0;
    u32_t persp;
    light_state_t light_state;
    raster_ctx_t ctx;

    if (!r || !r->surf || !mesh || !mesh->vertices || mesh->vertex_count == 0)
        return 0;

    if (!effective_bounds(r, &bounds))
        return 0;

    if (r->viewport.end.x < r->viewport.start.x ||
        r->viewport.end.y < r->viewport.start.y)
        return 0;

    blend = premult_blend_table[r->surf->pix_fmt];
    if (!blend)
        return 0;

    sw = r->surf->surf.end.x - r->surf->surf.start.x + 1;
    sh = r->surf->surf.end.y - r->surf->surf.start.y + 1;

    if (r->depth) {
        if (!r->depth->buf ||
            r->depth->width != sw || r->depth->height != sh) {
            if (mesh->flags & (IPGUI_MESH3D_DEPTH_TEST | IPGUI_MESH3D_DEPTH_WRITE))
                return 0;
        } else {
            depth = r->depth;
        }
    }

    if (mesh->indices) {
        if (mesh->index_count < 3)
            return 0;
        index_count = mesh->index_count;
    } else {
        if (mesh->vertex_count < 3)
            return 0;
        index_count = mesh->vertex_count;
    }

    if (!material) {
        default_mat = ipgui_material3d_default();
        mat = &default_mat;
    } else {
        mat = material;
    }

    model_mat = model ? *model : ipgui_mat4_identity();
    vp = ipgui_mat4_mul(&r->projection, &r->view);
    mat4_normal_matrix(&model_mat, &normal_mat);
    build_light_state(&light_state, r, mat);

    ctx.r = r;
    ctx.mesh = mesh;
    ctx.mat = mat;
    ctx.blend = blend;
    ctx.depth = depth;
    ctx.bounds = bounds;
    ctx.opacity = (float)mesh->opacity / 255.0f;
    ctx.flags = mesh->flags;
    ctx.use_texture = (((mesh->flags & IPGUI_MESH3D_TEXTURE) != 0) &&
                       mat->texture && mat->fragment ==
                       (ipgui_fragment_shader3d_fn)0) ? 1 : 0;
    ctx.light_state = &light_state;
    ctx.tex.level_count = 0;
    if (ctx.use_texture) {
        const ipgui_texture3d_t *t = mat->texture;
        while (t && t->pixels && t->width > 0 && t->height > 0 &&
               ctx.tex.level_count < IPGUI_3D_TEX_MIPS_MAX) {
            ctx.tex.levels[ctx.tex.level_count++] = t;
            t = t->next;
        }
        if (ctx.tex.level_count == 0)
            ctx.use_texture = 0;
    }

    for (i = 0; i + 2 < index_count; i += 3) {
        u32_t ia, ib, ic;
        const ipgui_vertex3d_t *va, *vb, *vc;
        clip_vertex_t shaded[3];
        clip_vertex_t poly_a[IPGUI_3D_CLIP_MAX_VERTS];
        clip_vertex_t poly_b[IPGUI_3D_CLIP_MAX_VERTS];
        screen_vertex_t screen[IPGUI_3D_CLIP_MAX_VERTS];
        clip_vertex_t *src, *dst;
        s32_t count, plane, src_is_a = 1;

        if (mesh->indices) {
            ia = mesh->indices[i];
            ib = mesh->indices[i + 1];
            ic = mesh->indices[i + 2];
        } else {
            ia = i;
            ib = i + 1;
            ic = i + 2;
        }
        if (ia >= mesh->vertex_count ||
            ib >= mesh->vertex_count ||
            ic >= mesh->vertex_count)
            continue;

        va = &mesh->vertices[ia];
        vb = &mesh->vertices[ib];
        vc = &mesh->vertices[ic];

        shade_vertex(&light_state, mesh, mat, &vp, &model_mat, &normal_mat, va, &shaded[0]);
        shade_vertex(&light_state, mesh, mat, &vp, &model_mat, &normal_mat, vb, &shaded[1]);
        shade_vertex(&light_state, mesh, mat, &vp, &model_mat, &normal_mat, vc, &shaded[2]);

        if (clip_vertex_inside_all(&shaded[0]) &&
            clip_vertex_inside_all(&shaded[1]) &&
            clip_vertex_inside_all(&shaded[2])) {
            count = 3;
            src = shaded;
        } else {
            poly_a[0] = shaded[0];
            poly_a[1] = shaded[1];
            poly_a[2] = shaded[2];
            count = 3;
            src = poly_a;
            for (plane = 0; plane < 6 && count >= 3; plane++) {
                dst = src_is_a ? poly_b : poly_a;
                count = clip_against_plane(src, count, dst,
                                           IPGUI_3D_CLIP_MAX_VERTS, plane);
                src = dst;
                src_is_a = !src_is_a;
            }
            if (count < 3)
                continue;
        }

        for (persp = 0; persp < (u32_t)count; persp++) {
            if (!project_vertex(r, &src[persp], &screen[persp]))
                break;
        }
        if (persp != (u32_t)count)
            continue;

        for (persp = 1; persp + 1 < (u32_t)count; persp++) {
            drawn += (u32_t)rasterize_triangle(&ctx, &screen[0],
                                               &screen[persp],
                                               &screen[persp + 1]);
        }
    }

    return drawn;
}

__IPGUI_API__ u32_t ipgui_render3d_draw_mesh(ipgui_render3d_t *r,
                                             const ipgui_mesh3d_t *mesh,
                                             const ipgui_mat4_t *model,
                                             const ipgui_texture3d_t *texture)
{
    ipgui_material3d_t mat = ipgui_material3d_default();

    mat.texture = texture;
    return ipgui_render3d_draw_mesh_ex(r, mesh, model, &mat);
}
