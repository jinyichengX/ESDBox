#include "ipgui_draw_pixel.h"

void ipgui_draw_pixel(
        ipgui_surf_t     * surf, 
        ipgui_aabb_t     * clip,
        ipgui_coord_t      x, 
        ipgui_coord_t      y, 
        ipgui_color_t      color, 
        u8_t               mask,
        u8_t               opacity,
        ipgui_blend_mode_t blend_mode)
{
    ipgui_aabb_t dest;
    dest.start.x = x;
    dest.start.y = y;
    dest.end.x   = x;
    dest.end.y   = y;
    
    ipgui_blend_color(surf,
        clip,
        &dest,
        color,
        opacity,
        &mask,
        &dest,
        blend_mode);
}