#include "foundry.h"
#include <stdlib.h>

#define LAYER_CAPACITY_LIMIT (1u<<27)

void layer_push(Frame *frame,size_t i,float inv,Color color,uint16_t id) {
    if (frame->layer_count>=frame->layer_capacity) {
        size_t next=frame->layer_capacity*2;
        if (next>LAYER_CAPACITY_LIMIT) return;
        Fragment *grown=realloc(frame->layers,next*sizeof(Fragment));
        if (!grown) return;
        frame->layers=grown;
        frame->layer_capacity=next;
    }
    int32_t slot=(int32_t)frame->layer_count++;
    frame->layers[slot]=(Fragment){inv,color,id,frame->sequence++,frame->head[i]};
    frame->head[i]=slot;
}

static int fragment_compare(const void *left,const void *right) {
    const Fragment *a=left,*b=right;
    if (a->inv>b->inv) return -1;
    if (a->inv<b->inv) return 1;
    return a->order<b->order ? -1 : a->order>b->order ? 1 : 0;
}

size_t sorted_fragments(const Frame *frame,size_t pixel,Fragment **out) {
    int32_t slot=frame->head[pixel];
    size_t count=0;
    for (int32_t s=slot;s>=0;s=frame->layers[s].next) count++;
    Fragment *items=malloc(count?count*sizeof(Fragment):1);
    if (!items) { *out=NULL; return 0; }
    size_t k=0;
    for (int32_t s=slot;s>=0;s=frame->layers[s].next) items[k++]=frame->layers[s];
    qsort(items,count,sizeof(Fragment),fragment_compare);
    *out=items;
    return count;
}

bool fragment_opaque(const Scene *scene,const Fragment *fragment) {
    return scene->objects[fragment->id-1].opacity>=1.0f;
}
