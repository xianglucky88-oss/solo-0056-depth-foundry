#include "foundry.h"
#include <math.h>

/* 正交取景：eye 与透视 orbit 同位置，视线方向一致，但投影忽略透视缩放。
   radius 固定为包围球取景半径，zoom 为相对放大倍数（1 时包围球在高度方向入画）。 */
Camera ortho_camera(Vec target,float yaw,float pitch,float radius,float zoom) {
    /* 与透视 orbit 相同的 eye 位置和视线方向，仅投影忽略透视缩放 */
    Vec offset=scale((Vec){cosf(pitch)*sinf(yaw),sinf(pitch),cosf(pitch)*cosf(yaw)},radius);
    Vec eye=add(target,offset), forward=unit(subtract(target,eye));
    Vec right=unit(cross(forward,(Vec){0,1,0}));
    return (Camera){eye,right,cross(right,forward),forward,.2f,zoom,true,radius};
}

/* 正交射线拾取：ndc_x/ndc_y 为 [-1,1]（y 向上），aspect 为帧宽/帧高。
   以指针像素中心实际看到的表面落点为准——正面三角、近裁之后的最近交点。 */
RayHit ortho_pick(const Mesh *mesh,const Rigid *rigid,Camera camera,
                  float ndc_x,float ndc_y,float aspect) {
    RayHit result={0};
    float half_height=camera.fit_radius/camera.zoom;
    float half_width=half_height*aspect;
    Vec origin=add(camera.eye,add(scale(camera.right,ndc_x*half_width),scale(camera.up,ndc_y*half_width)));
    Vec direction=camera.forward;
    for (size_t i=0;i<mesh->count;i++) {
        Triangle local=mesh->faces[i];
        Triangle world;
        for (int k=0;k<3;k++) world.v[k]=rigid ? rigid_apply(rigid,local.v[k]) : local.v[k];
        Vec normal=face_normal(world);
        /* 平行视线背面剔除：正面法向与视线反向，点积为负 */
        if (dot(normal,direction)>-1e-9f) continue;
        Vec edge1=subtract(world.v[1],world.v[0]);
        Vec edge2=subtract(world.v[2],world.v[0]);
        Vec pvec=cross(direction,edge2);
        float det=dot(edge1,pvec);
        if (fabsf(det)<1e-12f) continue;
        Vec tvec=subtract(origin,world.v[0]);
        float u=dot(tvec,pvec)/det;
        if (u<0 || u>1) continue;
        Vec qvec=cross(tvec,edge1);
        float v=dot(direction,qvec)/det;
        if (v<0 || u+v>1) continue;
        float t=dot(edge2,qvec)/det;
        /* 近裁：相机后方/贴近的交点不算可见表面 */
        if (t<camera.near) continue;
        if (!result.hit || t<result.along) {
            result.hit=true;
            result.along=t;
            result.point=add(origin,scale(direction,t));
        }
    }
    return result;
}

Vec mesh_center(const Mesh *mesh) {
    Vec low=mesh->faces[0].v[0], high=low;
    for (size_t i=0;i<mesh->count;i++) for (int j=0;j<3;j++) {
        Vec v=mesh->faces[i].v[j];
        low=(Vec){fminf(low.x,v.x),fminf(low.y,v.y),fminf(low.z,v.z)};
        high=(Vec){fmaxf(high.x,v.x),fmaxf(high.y,v.y),fmaxf(high.z,v.z)};
    }
    return scale(add(low,high),.5f);
}

float mesh_span(const Mesh *mesh,Vec center) {
    float farthest=0;
    for (size_t i=0;i<mesh->count;i++) for (int j=0;j<3;j++) {
        Vec d=subtract(mesh->faces[i].v[j],center);
        float r=sqrtf(dot(d,d));
        if (r>farthest) farthest=r;
    }
    return farthest;
}
