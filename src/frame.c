#include "foundry.h"
#include <stdlib.h>

#define SLOT_SIDE_BIT 0x80000000u
#define SLOT_FACE_MASK 0x7fffffffu

uint32_t pack_slot(size_t face,unsigned side) {
    return (uint32_t)(face & SLOT_FACE_MASK) | (side ? SLOT_SIDE_BIT : 0);
}
size_t slot_face(uint32_t slot) { return slot & SLOT_FACE_MASK; }
unsigned slot_side(uint32_t slot) { return (slot & SLOT_SIDE_BIT) ? 1u : 0u; }

bool frame_init(Frame *frame,int width,int height) {
    if (width<1 || height<1 || width>4096 || height>4096) return false;
    size_t count=(size_t)width*height;
    *frame=(Frame){width,height,calloc(count,3),calloc(count,sizeof(float)),calloc(count,sizeof(uint16_t)),calloc(count,sizeof(uint32_t))};
    if (frame->rgb && frame->depth && frame->owner && frame->slot) return true;
    frame_destroy(frame);
    return false;
}

void frame_destroy(Frame *frame) {
    free(frame->rgb); free(frame->depth); free(frame->owner); free(frame->slot);
    *frame=(Frame){0};
}
