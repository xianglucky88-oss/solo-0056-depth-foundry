#include "foundry.h"

void highlight(Frame *frame,uint16_t selected) {
    if (!selected) return;
    for (int ly=0;ly<frame->tile_height;ly++) for (int lx=0;lx<frame->tile_width;lx++) {
        int x=frame->origin_x+lx, y=frame->origin_y+ly;
        if (pick_owner(frame,x,y)!=selected) continue;
        /*
         * A pixel is outlined only when it is genuinely on the selected
         * surface's silhouette.  Neighbours come from canvas coordinates, so a
         * tile's one-pixel apron supplies continuity across export crops and a
         * crop edge running through the object never grows an artificial line.
         */
        if (pick_owner(frame,x-1,y)==selected && pick_owner(frame,x+1,y)==selected && pick_owner(frame,x,y-1)==selected && pick_owner(frame,x,y+1)==selected) continue;
        size_t i=((size_t)ly*frame->tile_width+lx)*3;
        frame->rgb[i]=255;
        frame->rgb[i+1]=208;
        frame->rgb[i+2]=104;
    }
}
