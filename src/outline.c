#include "foundry.h"

static bool pixel_selected(const Frame *frame,const Scene *scene,int x,int y,uint16_t selected) {
    if (x<0 || y<0 || x>=frame->width || y>=frame->height) return false;
    if (frame->last_mode!=BEAUTY) return frame->owner[(size_t)y*frame->width+x]==selected;
    uint16_t owners[8];
    size_t count=visible_owners(frame,scene,x,y,owners,8);
    for (size_t i=0;i<count;i++) if (owners[i]==selected) return true;
    return false;
}

void highlight(Frame *frame,const Scene *scene,uint16_t selected) {
    if (!selected) return;
    for (int y=0;y<frame->height;y++) for (int x=0;x<frame->width;x++) {
        if (!pixel_selected(frame,scene,x,y,selected)) continue;
        if (pixel_selected(frame,scene,x-1,y,selected) && pixel_selected(frame,scene,x+1,y,selected)
            && pixel_selected(frame,scene,x,y-1,selected) && pixel_selected(frame,scene,x,y+1,selected)) continue;
        size_t i=((size_t)y*frame->width+x)*3;
        frame->rgb[i]=255;
        frame->rgb[i+1]=208;
        frame->rgb[i+2]=104;
    }
}
