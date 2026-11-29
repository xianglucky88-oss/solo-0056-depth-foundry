#include "foundry.h"
#include <math.h>

/*
 * 直接对世界空间三角形做射线求交，而不是只读归属缓冲：
 * 近裁剪切掉部分三角形后，屏幕上仍然可见的残片像素能落到实际交点。
 * 交点再经视空间近平面与深度缓冲校验，保证取到的是看得见的表面。
 */
static bool ray_triangle(Vec origin,Vec dir,const Triangle *tri,float *t,float *u,float *v) {
    Vec e1=subtract(tri->v[1],tri->v[0]);
    Vec e2=subtract(tri->v[2],tri->v[0]);
    Vec p=cross(dir,e2);
    float det=dot(e1,p);
    if (fabsf(det)<1e-12f) return false;
    float inv=1/det;
    Vec s=subtract(origin,tri->v[0]);
    float bu=dot(s,p)*inv;
    if (bu<0 || bu>1) return false;
    Vec q=cross(s,e1);
    float bv=dot(dir,q)*inv;
    if (bv<0 || bu+bv>1) return false;
    float hit=dot(e2,q)*inv;
    if (hit<=1e-6f) return false;
    *t=hit; *u=bu; *v=bv;
    return true;
}

PickHit ray_pick(const Scene *scene,const Frame *frame,Camera camera,int px,int py) {
    PickHit result={0};
    if (!frame || px<0 || py<0 || px>=frame->width || py>=frame->height) return result;
    uint16_t owner=frame->owner[(size_t)py*frame->width+px];
    if (!owner || owner>scene->count) return result;
    /* 由投影像素重建世界射线：project 中 x=w/2 + rx*h/2*zoom/z */
    float z=1.0f;
    float rx=((px+.5f)-frame->width*.5f)/(frame->height*.5f*camera.zoom)*z;
    float ry=-((py+.5f)-frame->height*.5f)/(frame->height*.5f*camera.zoom)*z;
    Vec dir=unit(add(camera.forward,add(scale(camera.right,rx),scale(camera.up,ry))));
    const Object *object=&scene->objects[owner-1];
    float best=INFINITY, best_u=0, best_v=0;
    size_t best_face=0;
    for (size_t f=0;f<object->mesh.count;f++) {
        Triangle world=object_face(object,object->mesh.faces[f]);
        /* 与渲染一致地剔除背面，只拾取朝向相机的面 */
        Vec normal=face_normal(world);
        if (dot(normal,subtract(camera.eye,world.v[0]))<=0) continue;
        float t,u,v;
        if (ray_triangle(camera.eye,dir,&world,&t,&u,&v) && t<best) {
            Vec hit=add(camera.eye,scale(dir,t));
            Vec view=camera_space(camera,hit);
            /* 落在近平面之后的部分不参与拾取：被裁掉的三角形残片仍由其余交点命中 */
            if (view.z<camera.near) continue;
            best=t; best_u=u; best_v=v; best_face=f;
        }
    }
    if (!isfinite(best)) return result;
    Vec point=add(camera.eye,scale(dir,best));
    /* project 接收视空间点：先变换再投影，与渲染管线一致 */
    Vec view=camera_space(camera,point);
    PixelVertex pv=project(frame,camera,view);
    int sx=(int)floor(pv.x), sy=(int)floor(pv.y);
    if (sx<0 || sy<0 || sx>=frame->width || sy>=frame->height) return result;
    if (frame->owner[(size_t)sy*frame->width+sx]!=owner) return result;
    float stored=frame->depth[(size_t)sy*frame->width+sx];
    if (fabsf(pv.inv-stored)>1e-3f*fmaxf(1e-5f,fabsf(stored))) return result;
    result.hit=true;
    result.owner=owner;
    result.face=best_face;
    result.point=point;
    (void)best_u; (void)best_v;
    return result;
}
