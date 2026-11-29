#include "foundry.h"
#include <math.h>

bool ray_triangle(Ray ray,const DVec tri[3],double *distance) {
    const double eps=1e-12;
    DVec edge1=dsub(tri[1],tri[0]);
    DVec edge2=dsub(tri[2],tri[0]);
    DVec h=dcross(ray.dir,edge2);
    double a=ddot(edge1,h);
    if (fabs(a)<=eps) return false;
    double f=1/a;
    DVec s=dsub(ray.origin,tri[0]);
    double u=f*ddot(s,h);
    if (u<0 || u>1) return false;
    DVec q=dcross(s,edge1);
    double v=f*ddot(ray.dir,q);
    if (v<0 || u+v>1) return false;
    double t=f*ddot(edge2,q);
    if (t<=eps) return false;
    *distance=t;
    return true;
}

/* Every nonzero-area face is pickable: back-facing and off-screen geometry is
   still hit by a ray, and edge/vertex intersections count. */
size_t pick_ray(const Scene *scene,Ray ray) {
    size_t chosen=(size_t)-1;
    double nearest=INFINITY;
    for (size_t i=0;i<scene->count;i++) {
        const Node *node=&scene->nodes[i];
        if (!node->active) continue;
        for (size_t f=0;f<node->mesh.count;f++) {
            DVec tri[3];
            node_world_face_d(scene,i,f,tri);
            if (!triangle_nonzero(tri)) continue;
            double hit;
            if (ray_triangle(ray,tri,&hit) && hit<nearest) { nearest=hit; chosen=i; }
        }
    }
    return chosen;
}

Ray camera_ray(const Camera *camera,const Frame *frame,int x,int y) {
    float ndc_x=((float)x+.5f-frame->width*.5f)/(frame->height*.5f*camera->zoom);
    float ndc_y=((float)y+.5f-frame->height*.5f)/-(frame->height*.5f*camera->zoom);
    DVec dir=dunit(dadd(dadd(dmul(dvec_of(camera->right),ndc_x),
                           dmul(dvec_of(camera->up),ndc_y)),
                       dvec_of(camera->forward)));
    return (Ray){dvec_of(camera->eye),dir};
}

uint16_t pick_owner(const Frame *frame,int x,int y) {
    if (x<0 || y<0 || x>=frame->width || y>=frame->height) return 0;
    return frame->owner[(size_t)y*frame->width+x];
}
