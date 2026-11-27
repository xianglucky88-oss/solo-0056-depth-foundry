#include "foundry.h"

void write_pixel(Frame *frame,size_t i,float inv,Color color,uint16_t id) {
    if (inv<=frame->depth[i]) return;
    frame->depth[i]=inv;
    frame->owner[i]=id;
    frame->rgb[3*i]=color.r;
    frame->rgb[3*i+1]=color.g;
    frame->rgb[3*i+2]=color.b;
}
