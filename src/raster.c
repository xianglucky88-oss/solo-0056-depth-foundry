#include "foundry.h"
#include <math.h>

static void draw_pixels(Frame *frame,const PixelVertex v[3],Color color,uint16_t id,bool layered) {
    float area=edge(v[0],v[1],v[2].x,v[2].y);
    if (fabsf(area)<1e-7f) return;
    float min_x=fmaxf(0, floorf(fminf(v[0].x,fminf(v[1].x,v[2].x))));
    float max_x=fminf(frame->width-1, ceilf(fmaxf(v[0].x,fmaxf(v[1].x,v[2].x))));
    float min_y=fmaxf(0, floorf(fminf(v[0].y,fminf(v[1].y,v[2].y))));
    float max_y=fminf(frame->height-1, ceilf(fmaxf(v[0].y,fmaxf(v[1].y,v[2].y))));
    if (min_x>max_x || min_y>max_y) return;
    for (int y=(int)min_y;y<=(int)max_y;y++) {
        for (int x=(int)min_x;x<=(int)max_x;x++) {
            float a=edge(v[1],v[2],x+.5f,y+.5f)/area;
            float b=edge(v[2],v[0],x+.5f,y+.5f)/area;
            float c=edge(v[0],v[1],x+.5f,y+.5f)/area;
            if (a<0 || b<0 || c<0) continue;
            float inv=a*v[0].inv+b*v[1].inv+c*v[2].inv;
            size_t index=(size_t)y*frame->width+x;
            if (layered) layer_push(frame,index,inv,color,id);
            else write_pixel(frame,index,inv,color,id);
        }
    }
}

void rasterize(Frame *frame,const PixelVertex v[3],Color color,uint16_t id) {
    draw_pixels(frame,v,color,id,false);
}

void rasterize_layer(Frame *frame,const PixelVertex v[3],Color color,uint16_t id) {
    draw_pixels(frame,v,color,id,true);
}
