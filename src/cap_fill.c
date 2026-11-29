#include "foundry.h"
#include <math.h>
#include <stdlib.h>

/*
 * 截面逐像素填充：对每个像素做相机射线-切面求交，再在切面二维基组里做
 * 射线-闭合环的奇偶计数，奇数在实体内才写入截面；嵌套闭壳由此严格得到
 * 实体/空腔由外向内交替，空腔不会被填死。写入仍走逆深度测试，被挡住或
 * 被近面裁掉的截面不会透出。
 */

static Color cap_color(Color base,Vec normal,Mode mode,Vec point,Vec axis_u,Vec axis_v) {
    if (mode==NORMAL) return encode_normal(normal);
    if (mode==DEPTH) return (Color){0}; /* 深度按射线求交的真实距离编码 */
    float stripe_u=dot(point,axis_u);
    float stripe_v=dot(point,axis_v);
    float phase=fmodf(fabsf(stripe_u+stripe_v)*1.7f,1.0f);
    float band=phase<.22f ? .72f : 1.0f;
    Color shaded=shade(base,normal);
    return (Color){(uint8_t)(shaded.r*band),(uint8_t)(shaded.g*band),(uint8_t)(shaded.b*band)};
}

void draw_cap_pixels(Frame *frame,const Loops *loops,ClipPlane plane,Camera camera,Color base,uint16_t id,Mode mode) {
    if (loops->count==0) return;
    Vec axis_u, axis_v;
    plane_basis(plane.normal,&axis_u,&axis_v);
    Vec face_n=plane.flip ? scale(plane.normal,-1) : plane.normal;
    Vec point_on=camera_space(camera,plane.point);
    Vec n_view=(Vec){dot(plane.normal,camera.right),dot(plane.normal,camera.up),dot(plane.normal,camera.forward)};
    float factor=frame->height*.5f*camera.zoom;
    for (int y=0;y<frame->height;y++) {
        for (int x=0;x<frame->width;x++) {
            size_t i=(size_t)y*frame->width+x;
            float sx=((float)x+.5f-frame->width*.5f)/factor;
            float sy=(frame->height*.5f-((float)y+.5f))/factor;
            Vec ray=unit((Vec){sx,sy,1});
            float denominator=dot(ray,n_view);
            if (fabsf(denominator)<1e-7f) continue;
            /* 视空间以相机为原点：射线 r*t 与切面 (r*t)·n_view = point_on·n_view 求交 */
            float t=dot(point_on,n_view)/denominator;
            if (t<camera.near) continue; /* 被近面裁掉 */
            Vec hit_view=scale(ray,t);
            float inv=1/hit_view.z;
            if (inv<=frame->depth[i]) continue; /* 被更近的表面挡住，不透出 */
            Vec ray_world=unit(add(add(scale(camera.right,ray.x),scale(camera.up,ray.y)),scale(camera.forward,ray.z)));
            Vec hit=add(camera.eye,scale(ray_world,t));
            Vec rel=subtract(hit,plane.point);
            float qu=dot(rel,axis_u), qv=dot(rel,axis_v);
            int crossings=0;
            for (size_t l=0;l<loops->count;l++) {
                const Loop *loop=&loops->loops[l];
                for (size_t k=0;k<loop->count;k++) {
                    Vec a=loop->points[k], b=loop->points[(k+1)%loop->count];
                    float au=dot(subtract(a,plane.point),axis_u), av=dot(subtract(a,plane.point),axis_v);
                    float bu=dot(subtract(b,plane.point),axis_u), bv=dot(subtract(b,plane.point),axis_v);
                    /* 标准 2D 射线（+u 方向）与线段的奇偶穿越规则 */
                    if ((av>qv)!=(bv>qv)) {
                        float edge_u=au+(qv-av)*(bu-au)/(bv-av);
                        if (edge_u>qu) crossings++;
                    }
                }
            }
            if (!(crossings&1)) continue; /* 空腔或外部：不填截面 */
            Color color;
            if (mode==DEPTH) color=encode_depth(inv);
            else color=cap_color(base,face_n,mode,hit,axis_u,axis_v);
            frame->depth[i]=inv;
            frame->owner[i]=id;
            frame->rgb[3*i]=color.r;
            frame->rgb[3*i+1]=color.g;
            frame->rgb[3*i+2]=color.b;
            frame->cap[i]=1;
        }
    }
}

/* 切面位置辅助框：四条细四边形边，不参与拾取（owner=0），同样经过深度测试 */
void draw_plane_helper(Frame *frame,ClipPlane plane,Camera camera) {
    Vec u,v;
    plane_basis(plane.normal,&u,&v);
    const float half=2.0f;
    Vec corners[4]={
        add(plane.point,add(scale(u,-half),scale(v,-half))),
        add(plane.point,add(scale(u, half),scale(v,-half))),
        add(plane.point,add(scale(u, half),scale(v, half))),
        add(plane.point,add(scale(u,-half),scale(v, half)))
    };
    Color line={255,214,110};
    Vec n=unit(plane.normal);
    for (int e=0;e<4;e++) {
        Vec a=corners[e], b=corners[(e+1)%4];
        Vec side=scale(n,0.018f);
        Vec quad[4]={add(a,side),add(b,side),subtract(b,side),subtract(a,side)};
        Vec view[4];
        for (int k=0;k<4;k++) view[k]=camera_space(camera,quad[k]);
        /* 近裁剪（四边形），再扇形栅格化 */
        Vec clipped[8];
        size_t count=0;
        for (int k=0;k<4;k++) {
            Vec p=view[k], q=view[(k+1)%4];
            bool pin=p.z>=camera.near, qin=q.z>=camera.near;
            if (pin) clipped[count++]=p;
            if (pin!=qin) {
                float tt=(camera.near-p.z)/(q.z-p.z);
                Vec hit=add(p,scale(subtract(q,p),tt));
                hit.z=camera.near;
                clipped[count++]=hit;
            }
        }
        if (count<3) continue;
        PixelVertex origin=project(frame,camera,clipped[0]);
        for (size_t j=1;j+1<count;j++) {
            PixelVertex tri[3]={origin,project(frame,camera,clipped[j]),project(frame,camera,clipped[j+1])};
            rasterize(frame,tri,line,0);
        }
    }
}
