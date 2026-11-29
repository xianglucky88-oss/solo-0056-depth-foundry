#include "foundry.h"
#include <math.h>
#include <stdlib.h>

/*
 * A brush stroke is a screen-space segment. Every pixel center the segment
 * crosses is visited (DDA), so a thin face squeezed between two mouse samples
 * still gets painted when any of its visible pixels is swept.
 */
static void paint_pixel(Frame *frame,Scene *scene,uint16_t selected,size_t material,Color color,int x,int y) {
    if (x<0 || y<0 || x>=frame->width || y>=frame->height) return;
    size_t index=(size_t)y*frame->width+x;
    /* Only what is actually visible, and only on the selected object. */
    uint16_t owner=frame->owner[index];
    if (owner!=selected) return;
    uint32_t slot=frame->slot[index];
    size_t face=slot_face(slot);
    unsigned side=slot_side(slot);
    Object *object=&scene->objects[owner-1];
    if (face>=object->mesh.count) return;
    /* Only faces sharing the material chosen for the session. */
    if (object->materials.faces[face].material!=material) return;
    if (!paint_ensure(&object->paint,object->mesh.count)) return;
    FacePaint *state=&object->paint.faces[face];
    /* The whole source triangle side receives the color; the other side is untouched. */
    if (side==FACE_SIDE_BACK) { state->back=true; state->back_color=color; }
    else { state->front=true; state->front_color=color; }
}

void paint_stroke(Frame *frame,Scene *scene,uint16_t selected,size_t material,Color color,int x0,int y0,int x1,int y1) {
    int dx=abs(x1-x0), dy=abs(y1-y0);
    int sx=x0<x1 ? 1 : -1;
    int sy=y0<y1 ? 1 : -1;
    int err=dx-dy;
    int x=x0,y=y0;
    /* Integer DDA over pixel centers; each pixel is painted at most once. */
    for (;;) {
        paint_pixel(frame,scene,selected,material,color,x,y);
        if (x==x1 && y==y1) break;
        int e2=2*err;
        if (e2>-dy) { err-=dy; x+=sx; }
        if (e2< dx) { err+=dx; y+=sy; }
    }
}
