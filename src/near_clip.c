#include "foundry.h"

/* 同步裁剪视空间三角，并对世界空间顶点用相同的插值参数，保证栅格化拿到真实世界位置 */
size_t clip_near_world(const Triangle *view,const Triangle *world,float near,Vec view_out[4],Vec world_out[4]) {
    size_t count=0;
    for (int i=0;i<3;i++) {
        int j=(i+1)%3;
        Vec va=view->v[i], vb=view->v[j];
        bool a_in=va.z>=near, b_in=vb.z>=near;
        if (a_in) {
            view_out[count]=va;
            world_out[count]=world->v[i];
            count++;
        }
        if (a_in!=b_in) {
            float t=(near-va.z)/(vb.z-va.z);
            view_out[count]=add(va,scale(subtract(vb,va),t));
            view_out[count].z=near;
            world_out[count]=add(world->v[i],scale(subtract(world->v[j],world->v[i]),t));
            count++;
        }
    }
    return count;
}

