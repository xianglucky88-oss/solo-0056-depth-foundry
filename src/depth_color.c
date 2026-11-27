#include "foundry.h"
#include <math.h>

Color encode_depth(float inv) {
    float distance=1/inv;
    uint8_t value=(uint8_t)roundf(255*fmaxf(0,fminf(1,1-(distance-.2f)/14)));
    return (Color){value,value,value};
}

void frame_grayscale(Frame *frame) {
    for (size_t i=0;i<(size_t)frame->width*frame->height;i++) {
        if (frame->owner[i]==0) continue;
        Color gray=encode_depth(frame->depth[i]);
        frame->rgb[3*i]=gray.r;
        frame->rgb[3*i+1]=gray.g;
        frame->rgb[3*i+2]=gray.b;
    }
}
