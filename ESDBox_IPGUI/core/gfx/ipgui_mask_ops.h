// /* 这个文件是用来做mask的逻辑运算的 */
// #ifndef IPGUI_MASK_OPS_H
// #define IPGUI_MASK_OPS_H

// #ifdef __cplusplus
// extern "C" {
// #endif

// #include "ipgui_core.h"

// /* 抗锯齿等级 */
// typedef enum {
//   IPGUI_MASK_LV_8x8, /* 抗锯齿等级x8 256级 */
//   IPGUI_MASK_LV_7x7, /* 抗锯齿等级x7 128级*/
//   IPGUI_MASK_LV_6x6, /* 抗锯齿等级x6 64级 */
//   IPGUI_MASK_LV_5x5, /* 抗锯齿等级x5 32级 */
//   IPGUI_MASK_LV_4x4, /* 抗锯齿等级x4 16级 */
//   IPGUI_MASK_LV_3x3, /* 抗锯齿等级x3 8级 */
//   IPGUI_MASK_LV_2x2, /* 抗锯齿等级x2 4级 */
//   IPGUI_MASK_LV_1x1, /* 抗锯齿等级x1 1级 */
// }ipgui_mask_lv_t;

// typedef struct {
//   u8_t * mask;   /* mask图指针 */
//   ipgui_mask_lv_t lv;
//   u32_t stride; /* 一行mask图的字节数 */
//   ipgui_coord_t w; /* mask图宽 */
//   ipgui_coord_t h; /* mask图高 */
// }igui_mask_map_t;

// typedef enum {
//   IPGUI_MASK_OP_AND, /* 与操作 */
//   IPGUI_MASK_OP_OR,  /* 或操作 */
//   IPGUI_MASK_OP_XOR, /* 异或操作 */
//   IPGUI_MASK_OP_NOT, /* 非操作 */
// }ipgui_mask_ops_t;

// static inline void ipgui_mask_map_and(igui_mask_map_t * map1, igui_mask_map_t * map2)
// {

// }

// static inline void ipgui_mask_map_combine(igui_mask_map_t * map1, igui_mask_map_t * map2, ipgui_mask_ops_t op)
// {
  
// }

// #ifdef __cplusplus
// }
// #endif
// #endif
