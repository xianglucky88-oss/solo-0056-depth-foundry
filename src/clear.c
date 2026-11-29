#include "foundry.h"
#include <string.h>

void frame_clear(Frame *frame) {
    size_t count=(size_t)frame->tile_width*frame->tile_height;
    memset(frame->depth,0,count*sizeof(float));
    memset(frame->owner,0,count*sizeof(uint16_t));
    for (int y=0;y<frame->tile_height;y++) {
        /* The background gradient follows the full canvas, not the tile, so a
           crop decodes to exactly the same pixels as the full-size render. */
        unsigned row=(unsigned)(frame->origin_y+y);
        unsigned tint=(unsigned)(24*row/(unsigned)frame->height);
        for (int x=0;x<frame->tile_width;x++) {
            size_t p=((size_t)y*frame->tile_width+x)*3;
            frame->rgb[p]=(uint8_t)(15+tint);
            frame->rgb[p+1]=(uint8_t)(23+tint);
            frame->rgb[p+2]=(uint8_t)(33+tint);
        }
    }
}
