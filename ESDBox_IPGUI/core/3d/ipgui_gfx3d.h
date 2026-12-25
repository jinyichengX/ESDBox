#ifndef IPGUI_GFX3D_H
#define IPGUI_GFX3D_H

#ifdef __cplusplus
extern "C" {
#endif

#include "ipgui_core.h"
#include "ipgui_color.h"
#include "ipgui_math3d.h"

/*
 * IPGUI 3D 渲染管线
 *
 * 与 2D 绘制层保持相同的分层思路：
 *   1. 数学层  ipgui_math3d.h：向量、矩阵、相机、投影
 *   2. 管线层  ipgui_render3d_draw_mesh_ex()：模型变换 → 顶点光照/材质 →
 *              clip 空间六面裁剪 → 透视除法 → 视口变换
 *   3. 光栅层  三角形 setup → 整数边函数 + top-left 规则 → 深度测试 →
 *              透视校正属性插值 → 纹理采样(mip/bilinear) → 光照/材质/自定义 shader
 *              → 雾效 → 与 2D 相同的 premult_blend_table 像素输出
 *
 * 内存/效率约定：
 *   - 零动态分配、无全局可变状态；所有渲染状态由调用者持有的 ipgui_render3d_t 保存
 *   - 深度缓冲由调用者提供，16bit/像素，尺寸与 surf->surf 区域一致；不提供深度缓冲时
 *     按调用顺序绘制（画家算法）
 *   - 三角形裁剪在栈上完成（最多 IPGUI_3D_CLIP_MAX_VERTS 个顶点）
 *   - 与 2D 的 surf/clip 约定一致：坐标空间为 surf->surf 的屏幕坐标；clip 可以传
 *     脏矩形；viewport 独立于 clip，分片重绘时不会把画面拉伸
 *   - 默认使用顶点光照（Gouraud，屏幕线性插值），可开启逐像素 Blinn-Phong；
 *     默认顶点色 Gouraud 插值，可开启透视校正顶点色；纹理 UV 始终透视校正
 */

#ifndef IPGUI_3D_CLIP_MAX_VERTS
#define IPGUI_3D_CLIP_MAX_VERTS 12
#endif

#ifndef IPGUI_3D_MAX_LIGHTS
#define IPGUI_3D_MAX_LIGHTS 4
#endif

typedef struct {
    ipgui_v3_t    pos;     /* 模型空间坐标 */
    ipgui_v3_t    normal;  /* 模型空间法线（光照或自定义 shader 使用） */
    ipgui_v2_t    uv;      /* 纹理坐标，左上角为 (0,0) */
    ipgui_color_t color;   /* 顶点颜色 RGBA */
} ipgui_vertex3d_t;

typedef enum {
    IPGUI_MESH3D_CULL_BACK        = 0x0001, /* 背面剔除：正面为从外侧看的 CCW 绕序 */
    IPGUI_MESH3D_DEPTH_TEST       = 0x0002, /* 深度测试：越小越近 */
    IPGUI_MESH3D_DEPTH_WRITE      = 0x0004, /* 通过深度测试后写深度 */
    IPGUI_MESH3D_LIGHTING         = 0x0008, /* 顶点方向光/点光源 + 环境光 */
    IPGUI_MESH3D_TEXTURE          = 0x0010, /* 使用材质纹理采样并乘以顶点颜色 */
    IPGUI_MESH3D_PIXEL_LIGHTING   = 0x0020, /* 逐像素 Blinn-Phong 光照 */
    IPGUI_MESH3D_PERSPECTIVE_COLOR = 0x0040, /* 顶点色透视校正插值 */
} ipgui_mesh3d_flag_t;

typedef struct {
    const ipgui_vertex3d_t *vertices;
    u32_t                   vertex_count;
    const u16_t            *indices;      /* NULL 表示按顶点顺序组成三角形 */
    u32_t                   index_count;  /* indices 为 NULL 时忽略，使用 vertex_count */
    u32_t                   flags;        /* ipgui_mesh3d_flag_t 位组合 */
    u8_t                    opacity;      /* 整体不透明度 0..255 */
} ipgui_mesh3d_t;

typedef enum {
    IPGUI_TEXTURE3D_CLAMP     = 0x0001, /* 默认 repeat，置位后 clamp 到边缘 */
    IPGUI_TEXTURE3D_BILINEAR  = 0x0002, /* 双线性滤波，默认最近邻 */
    IPGUI_TEXTURE3D_MIRROR    = 0x0004, /* 镜像重复 */
    IPGUI_TEXTURE3D_TRILINEAR = 0x0008, /* 三线性 mipmap 过滤（需要 next 链与 BILINEAR） */
} ipgui_texture3d_flag_t;

typedef struct ipgui_texture3d {
    const u8_t     *pixels;
    u16_t           width;
    u16_t           height;
    ipgui_pix_fmt_t format;
    u32_t           flags; /* ipgui_texture3d_flag_t 位组合 */
    /* 可选 mip 链：下一级尺寸减半，最后一级 next 为 NULL */
    const struct ipgui_texture3d *next;
} ipgui_texture3d_t;

/* 16bit 深度缓冲：值越小越近，初始应清零为 0xFFFF */
typedef struct {
    u16_t        *buf;
    ipgui_coord_t width;
    ipgui_coord_t height;
} ipgui_depth3d_t;

typedef struct {
    ipgui_v3_t eye;
    ipgui_v3_t target;
    ipgui_v3_t up;
    float      fov_y;  /* 弧度 */
    float      near_z;
    float      far_z;
} ipgui_camera3d_t;

typedef enum {
    IPGUI_LIGHT3D_DIRECTIONAL = 0, /* position 为世界空间、指向光源的方向 */
    IPGUI_LIGHT3D_POINT       = 1, /* position 为世界空间位置 */
} ipgui_light3d_type_t;

typedef struct {
    ipgui_light3d_type_t type;
    ipgui_v3_t           position;
    ipgui_color_t        color;
    float                intensity; /* 光强倍率，通常为 1.0；0 表示不发光 */
    float                range;     /* 点光源衰减半径，<=0 表示不衰减 */
} ipgui_light3d_t;

typedef struct ipgui_material3d ipgui_material3d_t;
typedef struct ipgui_render3d   ipgui_render3d_t;

/* 逐像素片元数据，传给自定义 fragment shader */
typedef struct {
    ipgui_v3_t    world_pos;
    ipgui_v3_t    world_normal; /* 已归一化 */
    ipgui_v2_t    uv;           /* 已应用材质的 uv_scale / uv_offset */
    ipgui_color_t color;        /* 顶点色（未叠加材质和光照） */
    float         depth;        /* NDC 深度映射到 [0,1] */
} ipgui_fragment3d_t;

/* 自定义片元着色：写 out_color 并返回 1 保留片元，返回 0 丢弃该片元。
 * 自定义 shader 启用时内建光照/纹理/自发光不会自动执行，由回调自行决定；
 * mesh opacity、渲染雾效和最终 premult blend 仍由管线统一处理。 */
typedef s32_t (*ipgui_fragment_shader3d_fn)(
    const ipgui_render3d_t   *r,
    const ipgui_material3d_t *mat,
    const ipgui_fragment3d_t *frag,
    ipgui_color_t            *out_color);

struct ipgui_material3d {
    ipgui_color_t diffuse;           /* 基础色，默认白色，与顶点色相乘 */
    ipgui_color_t specular;          /* 高光颜色，默认黑色 */
    ipgui_color_t emissive;          /* 自发光 RGB，默认黑色 */
    float         shininess;         /* Blinn-Phong 高光指数，默认 32 */
    float         specular_strength; /* 高光强度 0..1，默认 0 */
    float         lod_bias;          /* mipmap LOD 偏移，默认 0 */
    ipgui_v2_t    uv_scale;          /* UV 缩放，默认 (1,1) */
    ipgui_v2_t    uv_offset;         /* UV 偏移，默认 (0,0) */
    const ipgui_texture3d_t      *texture;
    ipgui_fragment_shader3d_fn    fragment;
    void                         *user_data;
};

typedef enum {
    IPGUI_RENDER3D_FOG = 0x0001, /* 开启基于深度的线性雾 */
} ipgui_render3d_flag_t;

struct ipgui_render3d {
    ipgui_surf_t *surf;        /* 目标表面，像素格式与 2D 一致 */
    ipgui_aabb_t  clip;        /* 有效裁剪区（与 surf->surf 求交后使用） */
    ipgui_aabb_t  viewport;    /* NDC -> 屏幕的映射区域，默认等于 surf->surf */
    ipgui_depth3d_t *depth;    /* 可选深度缓冲，尺寸必须等于 surf->surf 区域 */
    ipgui_mat4_t  view;
    ipgui_mat4_t  projection;
    ipgui_v3_t    camera_pos;  /* 世界空间相机位置（用于高光/逐像素光照） */
    ipgui_color_t ambient;     /* 环境光 RGB */
    ipgui_light3d_t lights[IPGUI_3D_MAX_LIGHTS];
    u32_t         light_count;
    ipgui_color_t fog_color;
    float         fog_start;   /* 雾起始深度 [0,1] */
    float         fog_end;     /* 雾结束深度 [0,1] */
    u32_t         flags;       /* ipgui_render3d_flag_t 位组合 */
};

/* ---------------- 相机 ---------------- */

__IPGUI_API__ void ipgui_camera3d_init(ipgui_camera3d_t *cam,
                                       ipgui_v3_t eye,
                                       ipgui_v3_t target,
                                       ipgui_v3_t up,
                                       float fov_y,
                                       float near_z,
                                       float far_z);
__IPGUI_API__ void ipgui_camera3d_view(const ipgui_camera3d_t *cam,
                                       ipgui_mat4_t *view);
__IPGUI_API__ void ipgui_camera3d_projection(const ipgui_camera3d_t *cam,
                                             float aspect,
                                             ipgui_mat4_t *projection);

/* ---------------- 渲染上下文 ---------------- */

/* 初始化渲染上下文；clip 可为 NULL（使用整个 surf->surf），depth 可为 NULL */
__IPGUI_API__ void ipgui_render3d_begin(ipgui_render3d_t *r,
                                        ipgui_surf_t *surf,
                                        const ipgui_aabb_t *clip,
                                        ipgui_depth3d_t *depth);

/* 设置相机与视口；viewport 可为 NULL（使用 surf->surf） */
__IPGUI_API__ void ipgui_render3d_set_camera(ipgui_render3d_t *r,
                                             const ipgui_camera3d_t *cam,
                                             const ipgui_aabb_t *viewport);

/* 兼容旧接口：设置环境光 + 一盏方向光 */
__IPGUI_API__ void ipgui_render3d_set_light(ipgui_render3d_t *r,
                                            ipgui_v3_t direction,
                                            ipgui_color_t ambient,
                                            ipgui_color_t light);

/* 设置多光源（最多 IPGUI_3D_MAX_LIGHTS 盏，超出截断；lights=NULL 表示 0 盏） */
__IPGUI_API__ void ipgui_render3d_set_lights(ipgui_render3d_t *r,
                                             const ipgui_light3d_t *lights,
                                             u32_t count);

/* 设置线性深度雾；fog_end <= fog_start 等价于关闭 */
__IPGUI_API__ void ipgui_render3d_set_fog(ipgui_render3d_t *r,
                                          ipgui_color_t color,
                                          float start,
                                          float end);

/* 清空颜色/深度（只作用于当前 clip 与 surf 的交集区域） */
__IPGUI_API__ void ipgui_render3d_clear_color(ipgui_render3d_t *r,
                                              ipgui_color_t color);
__IPGUI_API__ void ipgui_render3d_clear_depth(ipgui_render3d_t *r,
                                              u16_t depth);

/* 纹理采样辅助：支持 mip 链 / 过滤 / wrap，供自定义 fragment shader 使用；
 * out 为 NULL 时不写入。返回 1 表示采样成功 */
__IPGUI_API__ s32_t ipgui_texture3d_sample(const ipgui_texture3d_t *tex,
                                           float u, float v, float lod,
                                           ipgui_color_t *out);

/* 默认材质：白色漫反射、无高光、无纹理、无自定义 shader */
__IPGUI_API__ ipgui_material3d_t ipgui_material3d_default(void);

/* 绘制一个网格，使用默认材质 + 可选纹理；
 * 返回实际经过裁剪并提交光栅器的三角形数量；参数无效/全部被剔除返回 0 */
__IPGUI_API__ u32_t ipgui_render3d_draw_mesh(ipgui_render3d_t *r,
                                             const ipgui_mesh3d_t *mesh,
                                             const ipgui_mat4_t *model,
                                             const ipgui_texture3d_t *texture);

/* 使用材质绘制网格：material 为 NULL 时使用默认材质 */
__IPGUI_API__ u32_t ipgui_render3d_draw_mesh_ex(ipgui_render3d_t *r,
                                                const ipgui_mesh3d_t *mesh,
                                                const ipgui_mat4_t *model,
                                                const ipgui_material3d_t *material);

#ifdef __cplusplus
}
#endif

#endif
