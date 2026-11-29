#include "foundry.h"
#include <math.h>
#include <stdlib.h>

/* 覆盖层与场景共用同一个深度缓冲：被挡住的路线像素不写入，转回去仍沿原 3D 路径重绘 */
void overlay_pixel(Frame *frame,int x,int y,float inv,Color color) {
    if (x<0 || y<0 || x>=frame->width || y>=frame->height) return;
    size_t i=(size_t)y*frame->width+x;
    float eps=1e-5f*fmaxf(1e-6f,frame->depth[i]);
    if (inv < frame->depth[i]-eps) return;
    frame->rgb[i*3]=color.r;
    frame->rgb[i*3+1]=color.g;
    frame->rgb[i*3+2]=color.b;
}

/* 视空间近平面裁剪：把位于近面之后的端点拉到 z=near */
static bool line_endpoints(Camera camera,Vec wa,Vec wb,Vec *ea,Vec *eb,bool *two) {
    Vec va=camera_space(camera,wa), vb=camera_space(camera,wb);
    bool ai=va.z>=camera.near, bi=vb.z>=camera.near;
    if (!ai && !bi) { *two=false; return false; }
    if (ai && bi) { *ea=va; *eb=vb; *two=true; return true; }
    float t=(camera.near-va.z)/(vb.z-va.z);
    Vec cut=add(va,scale(subtract(vb,va),t)); cut.z=camera.near;
    if (!ai) { *ea=cut; *eb=vb; } else { *ea=va; *eb=cut; }
    *two=true;
    return true;
}

void overlay_line(Frame *frame,Camera camera,Vec a,Vec b,Color color) {
    Vec va,vb; bool valid;
    if (!line_endpoints(camera,a,b,&va,&vb,&valid)) return;
    PixelVertex pa=project(frame,camera,va), pb=project(frame,camera,vb);
    int x0=(int)roundf(pa.x), y0=(int)roundf(pa.y);
    int x1=(int)roundf(pb.x), y1=(int)roundf(pb.y);
    int dx=abs(x1-x0), dy=abs(y1-y0), sx=x0<x1?1:-1, sy=y0<y1?1:-1;
    int err=dx-dy, steps=dx>dy?dx:dy;
    if (steps==0) { overlay_pixel(frame,x0,y0,pa.inv,color); return; }
    int x=x0,y=y0;
    for (int i=0;i<=steps;i++) {
        float t=(float)i/steps;
        float inv=pa.inv+(pb.inv-pa.inv)*t;
        overlay_pixel(frame,x,y,inv,color);
        int e2=2*err;
        if (e2>-dy) { err-=dy; x+=sx; }
        if (e2<dx) { err+=dx; y+=sy; }
    }
}

void overlay_marker(Frame *frame,Camera camera,Vec center,Color color) {
    Vec view=camera_space(camera,center);
    if (view.z<camera.near) return;
    PixelVertex pv=project(frame,camera,view);
    int cx=(int)roundf(pv.x), cy=(int)roundf(pv.y);
    const int radius=7;
    Color ring=color;
    for (int y=cy-radius;y<=cy+radius;y++)
        for (int x=cx-radius;x<=cx+radius;x++) {
            int d2=(x-cx)*(x-cx)+(y-cy)*(y-cy);
            if (d2>radius*radius || d2<(radius-3)*(radius-3)) continue;
            overlay_pixel(frame,x,y,pv.inv,ring);
        }
}
