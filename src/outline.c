#include "foundry.h"

void highlight(Frame *frame,uint16_t selected) {
    if (!selected) return;
    for (int y=0;y<frame->height;y++) for (int x=0;x<frame->width;x++) {
        if (pick_owner(frame,x,y)!=selected) continue;
        if (pick_owner(frame,x-1,y)==selected && pick_owner(frame,x+1,y)==selected && pick_owner(frame,x,y-1)==selected && pick_owner(frame,x,y+1)==selected) continue;
        size_t i=((size_t)y*frame->width+x)*3;
        frame->rgb[i]=255;
        frame->rgb[i+1]=208;
        frame->rgb[i+2]=104;
    }
}
