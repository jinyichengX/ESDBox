#ifndef IPGUI_DRAW_VECTOR_H
#define IPGUI_DRAW_VECTOR_H

#ifdef __cplusplus
extern "C" {
#endif

#include "ipgui_core.h"
#include "ipgui_prim.h"
#include "ipgui_blend.h"
#include "ipgui_graphic2.h"

typedef ipgui_coord_t ipgui_fix_coord_t; //26.6格式

typedef enum {
  IPGUI_POINT_TAG_ON,
  IPGUI_POINT_TAG_CONIC,
  IPGUI_POINT_TAG_CUBIC,
  IPGUI_POINT_TAG_OFF
} ipgui_point_tag_t;//tag：标记

typedef struct {
  struct {
    ipgui_fix_coord_t x;
    ipgui_fix_coord_t y;
  } * points;
  u16_t   point_num;
  u16_t   contour_num;
  u16_t * contours;
  u8_t  * point_tags;          /* ipgui_point_tag_t类型的值 */
}ipgui_outline_t;

typedef struct {
  ipgui_paint_t      paint;
  u8_t               opacity;
  ipgui_blend_mode_t blend_mode;
}ipgui_vector_style_t;

#ifdef __cplusplus
}
#endif

#endif /* IPGUI_DRAW_VECTOR_H */
