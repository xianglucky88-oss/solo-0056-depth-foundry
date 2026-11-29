#include "foundry.h"

/* pick_owner takes canvas coordinates, matching how the view converts clicks. */
uint16_t pick_owner(const Frame *frame,int x,int y) {
    if (x<frame->origin_x || y<frame->origin_y) return 0;
    if (x>=frame->origin_x+frame->tile_width || y>=frame->origin_y+frame->tile_height) return 0;
    return frame->owner[(size_t)(y-frame->origin_y)*frame->tile_width+(size_t)(x-frame->origin_x)];
}
