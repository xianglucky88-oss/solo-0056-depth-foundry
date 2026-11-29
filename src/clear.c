#include "foundry.h"
#include <string.h>

void frame_clear(Frame *frame) {
    size_t count=(size_t)frame->width*frame->height;
    memset(frame->depth,0,count*sizeof(float));
    memset(frame->owner,0,count*sizeof(uint16_t));
    memset(frame->world,0,count*sizeof(Vec));
    for (size_t i=0;i<count;i++) frame->face[i]=-1;
    for (int y=0;y<frame->height;y++) {
        unsigned tint=(unsigned)(24*y/frame->height);
        for (int x=0;x<frame->width;x++) {
            size_t pixel=(size_t)y*frame->width+x;
            frame->rgb[pixel*3]=(uint8_t)(15+tint);
            frame->rgb[pixel*3+1]=(uint8_t)(23+tint);
            frame->rgb[pixel*3+2]=(uint8_t)(33+tint);
        }
    }
}
