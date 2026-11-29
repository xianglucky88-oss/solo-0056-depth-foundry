#include "foundry.h"
#include <stdlib.h>

size_t visible_owners(const Frame *frame,const Scene *scene,int x,int y,uint16_t *owners,size_t capacity) {
    if (x<0 || y<0 || x>=frame->width || y>=frame->height) return 0;
    size_t pixel=(size_t)y*frame->width+x;
    if (frame->last_mode!=BEAUTY) {
        uint16_t id=frame->owner[pixel];
        if (id && capacity) owners[0]=id;
        return id ? 1 : 0;
    }
    if (frame->head[pixel]<0) return 0;
    Fragment *items;
    size_t count=sorted_fragments(frame,pixel,&items);
    if (!items) return 0;
    size_t total=0;
    for (size_t k=0;k<count;k++) {
        if (fragment_opaque(scene,&items[k])) { count=k+1; break; }
    }
    for (size_t k=0;k<count;k++) {
        uint16_t id=items[k].id;
        bool duplicate=false;
        for (size_t j=0;j<total;j++) if (owners[j]==id) { duplicate=true; break; }
        if (!duplicate && total<capacity) owners[total++]=id;
    }
    free(items);
    return total;
}

uint16_t pick_owner(const Frame *frame,const Scene *scene,int x,int y) {
    uint16_t owners[8];
    size_t count=visible_owners(frame,scene,x,y,owners,8);
    if (frame->last_mode!=BEAUTY) return count ? owners[0] : 0;
    for (size_t k=0;k<count;k++) {
        if (scene->objects[owners[k]-1].opacity>=.5f) return owners[k];
    }
    return 0;
}

uint16_t pierce_owner(const Frame *frame,const Scene *scene,int x,int y,uint16_t current) {
    uint16_t owners[8];
    size_t count=visible_owners(frame,scene,x,y,owners,8);
    if (count==0) return 0;
    for (size_t k=0;k<count;k++) {
        if (owners[k]==current) return owners[(k+1)%count];
    }
    return owners[0];
}
