#include "foundry.h"
#include <stdint.h>
#include <stdlib.h>

#define CANVAS_LIMIT 1000000

static bool product(size_t a,size_t b,size_t *out) {
    if (a!=0 && b>SIZE_MAX/a) return false;
    *out=a*b;
    return true;
}

bool frame_init_tile(Frame *frame,int width,int height,int origin_x,int origin_y,int tile_width,int tile_height) {
    if (width<1 || height<1 || width>CANVAS_LIMIT || height>CANVAS_LIMIT) return false;
    if (tile_width<1 || tile_height<1 || origin_x<0 || origin_y<0) return false;
    if (origin_x>width-tile_width || origin_y>height-tile_height) return false;
    size_t count;
    if (!product((size_t)tile_width,(size_t)tile_height,&count)) return false;
    *frame=(Frame){width,height,origin_x,origin_y,tile_width,tile_height,calloc(count,3),calloc(count,sizeof(float)),calloc(count,sizeof(uint16_t))};
    if (frame->rgb && frame->depth && frame->owner) return true;
    frame_destroy(frame);
    return false;
}

bool frame_init(Frame *frame,int width,int height) {
    return frame_init_tile(frame,width,height,0,0,width,height);
}

void frame_destroy(Frame *frame) {
    free(frame->rgb); free(frame->depth); free(frame->owner);
    *frame=(Frame){0};
}
