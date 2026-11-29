#include "foundry.h"
#include <math.h>

void rasterize(Frame *frame,const PixelVertex v[3],Color color,uint16_t id) {
    float area=edge(v[0],v[1],v[2].x,v[2].y);
    if (fabsf(area)<1e-7f) return;
    float left=(float)frame->origin_x, top=(float)frame->origin_y;
    float right=(float)(frame->origin_x+frame->tile_width-1), bottom=(float)(frame->origin_y+frame->tile_height-1);
    float min_x=fmaxf(left, floorf(fminf(v[0].x,fminf(v[1].x,v[2].x))));
    float max_x=fminf(right, ceilf(fmaxf(v[0].x,fmaxf(v[1].x,v[2].x))));
    float min_y=fmaxf(top, floorf(fminf(v[0].y,fminf(v[1].y,v[2].y))));
    float max_y=fminf(bottom, ceilf(fmaxf(v[0].y,fmaxf(v[1].y,v[2].y))));
    if (min_x>max_x || min_y>max_y) return;
    for (int y=(int)min_y;y<=(int)max_y;y++) {
        for (int x=(int)min_x;x<=(int)max_x;x++) {
            float a=edge(v[1],v[2],x+.5f,y+.5f)/area;
            float b=edge(v[2],v[0],x+.5f,y+.5f)/area;
            float c=edge(v[0],v[1],x+.5f,y+.5f)/area;
            if (a<0 || b<0 || c<0) continue;
            size_t i=(size_t)(y-frame->origin_y)*frame->tile_width+(size_t)(x-frame->origin_x);
            write_pixel(frame,i,a*v[0].inv+b*v[1].inv+c*v[2].inv,color,id);
        }
    }
}
