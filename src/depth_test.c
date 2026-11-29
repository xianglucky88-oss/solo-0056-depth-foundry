#include "foundry.h"

void write_pixel(Frame *frame,size_t i,float inv,Color color,uint16_t id) {
    if (inv<=frame->depth[i]) return;
    frame->depth[i]=inv;
    frame->owner[i]=id;
    frame->rgb[3*i]=color.r;
    frame->rgb[3*i+1]=color.g;
    frame->rgb[3*i+2]=color.b;
}

/* Plate pixels never win a depth tie: the live scene stays in front whenever
   it is equally close or closer, so a plate quad only covers a pixel that is
   strictly nearer than the surface currently stored there. */
void write_pixel_plate(Frame *frame,size_t i,float inv,Color color,uint16_t id) {
    if (inv<=frame->depth[i]) return;
    write_pixel(frame,i,inv,color,id);
}
