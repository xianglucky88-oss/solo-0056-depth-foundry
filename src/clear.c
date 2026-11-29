#include "foundry.h"
#include <string.h>

void frame_clear(Frame *frame) {
    size_t count=(size_t)frame->width*frame->height;
    memset(frame->depth,0,count*sizeof(float));
    memset(frame->owner,0,count*sizeof(uint16_t));
    for (size_t i=0;i<count;i++) frame->head[i]=-1;
    frame->layer_count=0;
    frame->sequence=0;
    for (int y=0;y<frame->height;y++) {
        unsigned tint=(unsigned)(24*y/frame->height);
        for (int x=0;x<frame->width;x++) {
            size_t p=((size_t)y*frame->width+x)*3;
            frame->rgb[p]=(uint8_t)(15+tint);
            frame->rgb[p+1]=(uint8_t)(23+tint);
            frame->rgb[p+2]=(uint8_t)(33+tint);
        }
    }
}
