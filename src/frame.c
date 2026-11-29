#include "foundry.h"
#include <stdlib.h>

bool frame_init(Frame *frame,int width,int height) {
    if (width<1 || height<1 || width>4096 || height>4096) return false;
    size_t count=(size_t)width*height;
    *frame=(Frame){width,height,calloc(count,3),calloc(count,sizeof(float)),calloc(count,sizeof(uint16_t))};
    if (frame->rgb && frame->depth && frame->owner) return true;
    frame_destroy(frame);
    return false;
}

void frame_destroy(Frame *frame) {
    free(frame->rgb); free(frame->depth); free(frame->owner);
    *frame=(Frame){0};
}

void frame_free(Frame *frame) {
    if (!frame) return;
    frame_destroy(frame);
    free(frame);
}
