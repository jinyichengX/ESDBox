/* 矢量渲染或多边形渲染 */

#include "ipgui_draw_vector.h"

typedef struct {
  ipgui_fix_coord_t xs, ys;   /* start point     */
  ipgui_fix_coord_t xc, yc;   /* control point   */
  ipgui_fix_coord_t xe, ye;   /* end point       */
}ipgui_conic_t;

typedef struct {
  ipgui_fix_coord_t xs, ys;   /* start point     */
  ipgui_fix_coord_t xc1, yc1; /* control point 1 */
  ipgui_fix_coord_t xc2, yc2; /* control point 2 */
  ipgui_fix_coord_t xe, ye;   /* end point       */
}ipgui_cubic_t;

typedef struct {
  ipgui_fix_coord_t x;
  ipgui_fix_coord_t y;
}ipgui_fix_vector_t;

typedef struct {
  ipgui_fix_vector_t start;
  ipgui_fix_vector_t end;
}ipgui_fix_aabb_t;

/* conic曲线细分seg1是从base开始点开始的第一段，seg2是到base结束点的的第二段 */
__IPGUI_STATIC__ void ipgui_split_conic(
  const ipgui_conic_t * base, 
  ipgui_conic_t       * seg1, 
  ipgui_conic_t       * seg2)
{
  ipgui_fix_coord_t p0x = base->xs, p0y = base->ys;
  ipgui_fix_coord_t p1x = base->xc, p1y = base->yc;
  ipgui_fix_coord_t p2x = base->xe, p2y = base->ye;
  ipgui_fix_coord_t ax, ay; /* P0 + P1 */
  ipgui_fix_coord_t bx, by; /* P1 + P2 */
  ipgui_fix_coord_t mx, my; /* 分割点 P(0.5) */

  ax = p0x + p1x;
  ay = p0y + p1y;
  bx = p1x + p2x;
  by = p1y + p2y;

  mx = (ax + bx) >> 2;
  my = (ay + by) >> 2;

  /* 前半段: P0 -> (P0+P1)/2 -> P(0.5) */
  seg1->xs = p0x;
  seg1->ys = p0y;
  seg1->xc = ax >> 1;
  seg1->yc = ay >> 1;
  seg1->xe = mx;
  seg1->ye = my;

  /* 后半段: P(0.5) -> (P1+P2)/2 -> P2 */
  seg2->xs = mx;
  seg2->ys = my;
  seg2->xc = bx >> 1;
  seg2->yc = by >> 1;
  seg2->xe = p2x;
  seg2->ye = p2y;
}

__IPGUI_API__ void ipgui_draw_vector(
  ipgui_surf_t         * surf,
  ipgui_aabb_t         * clip,
  ipgui_outline_t      * outline,
  ipgui_vector_style_t * style)
{
  /* get self aabb */
  ipgui_fix_aabb_t self;
  self.start.x = outline->points[0].x;
  self.start.y = outline->points[0].y;
  self.end.x   = outline->points[0].x;
  self.end.y   = outline->points[0].y;
  for (u16_t i = 1; i < outline->point_num; i ++) {
    if(outline->points[i].x < self.start.x)
        self.start.x = outline->points[i].x;
    if(outline->points[i].y < self.start.y)
        self.start.y = outline->points[i].y;
    if(outline->points[i].x > self.end.x)
        self.end.x   = outline->points[i].x;
    if(outline->points[i].y > self.end.y)
        self.end.y   = outline->points[i].y;
  }

  if (clip) {
    
  }
}