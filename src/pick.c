#include "foundry.h"

uint16_t pick_owner(const Frame *frame,int x,int y) {
    if (x<0 || y<0 || x>=frame->width || y>=frame->height) return 0;
    return frame->owner[(size_t)y*frame->width+x];
}

bool pick_cap(const Frame *frame,int x,int y) {
    if (x<0 || y<0 || x>=frame->width || y>=frame->height) return false;
    return frame->cap[(size_t)y*frame->width+x]!=0;
}
