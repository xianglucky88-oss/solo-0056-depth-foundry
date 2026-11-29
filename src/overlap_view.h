#ifndef OVERLAP_VIEW_H
#define OVERLAP_VIEW_H
#include "foundry.h"
#include "overlap.h"

void overlap_overlay(Frame *frame,const Object *object,uint16_t object_id,
                     const OverlapReport *report,Camera camera);
size_t overlap_pick(const Frame *frame,const Object *object,uint16_t object_id,
                    const OverlapReport *report,Camera camera,int x,int y,
                    size_t *out_faces,size_t capacity);
#endif
