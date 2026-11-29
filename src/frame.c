#include "foundry.h"
#include <stdlib.h>

#define LAYER_INITIAL_CAPACITY (1u<<16)

bool frame_init(Frame *frame,int width,int height) {
    if (width<1 || height<1 || width>4096 || height>4096) return false;
    size_t count=(size_t)width*height;
    *frame=(Frame){width,height,calloc(count,3),calloc(count,sizeof(float)),
        calloc(count,sizeof(uint16_t)),malloc(count*sizeof(int32_t)),
        malloc(LAYER_INITIAL_CAPACITY*sizeof(Fragment)),0,LAYER_INITIAL_CAPACITY,0,BEAUTY};
    if (frame->rgb && frame->depth && frame->owner && frame->head && frame->layers) {
        for (size_t i=0;i<count;i++) frame->head[i]=-1;
        return true;
    }
    frame_destroy(frame);
    return false;
}

void frame_destroy(Frame *frame) {
    free(frame->rgb); free(frame->depth); free(frame->owner);
    free(frame->head); free(frame->layers);
    *frame=(Frame){0};
}
