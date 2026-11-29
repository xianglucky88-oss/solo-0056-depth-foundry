#include "foundry.h"
#include <math.h>

/* Camera orbiting an arbitrary target. Matches the perspective of orbit():
   same near plane, same zoom, and the same right/up/forward construction.
   With t=yaw, p=pitch and c=cos t, s=sin t the constructed basis is
     right = (-c, 0, s)
     up    = (-s sin p, cos p, -c sin p)
     fwd   = (s cos p, sin p, c cos p). */
Camera turntable_camera(Vec target,float yaw,float pitch,float radius,float zoom) {
    Vec forward={cosf(pitch)*sinf(yaw),sinf(pitch),cosf(pitch)*cosf(yaw)};
    Vec eye=subtract(target,scale(forward,radius));
    Vec unit_forward=unit(forward);
    Vec right=unit(cross(unit_forward,(Vec){0,1,0}));
    return (Camera){eye,right,cross(right,unit_forward),unit_forward,.2f,zoom};
}

Camera orbit(float yaw,float pitch,float radius,float zoom) {
    Vec target={0,.65f,0};
    return turntable_camera(target,yaw,pitch,radius,zoom);
}

/* Each screen edge keeps one tenth of the frame clear, so content stays inside
   the central eight tenths of width and height. */
#define TURNTABLE_MARGIN .1f

/* For a vertex at q relative to the orbit center, writing h=hypot(qx,qz),
   radial = s qx + c qz and using the basis above, the view-space components are
     vx = -c qx + s qz
     vy = cos p qy - sin p radial
     vz = R + sin p qy + cos p radial
   The radius needed at one yaw is the maximum of the near, horizontal and
   vertical terms. Each term is a sinusoid (or an absolute sinusoid), so its
   exact maximum over the whole circle is a closed-form norm; these hold for
   every yaw, including angles between two output frames. The maximum over
   yaw and over vertices can be exchanged, so per-vertex bounds stay tight. */
static float vertex_radius(Vec q,int width,int height,float zoom,float near_plane,float pitch) {
    float cp=cosf(pitch), sp=sinf(pitch);
    float h=hypotf(q.x,q.z);
    float kx=(float)height*zoom/((1-2*TURNTABLE_MARGIN)*(float)width);
    float ky=zoom/(1-2*TURNTABLE_MARGIN);

    /* Near plane: vz >= near for every yaw. */
    float near_need=near_plane-sp*q.y+cp*h;

    /* Horizontal fit: kx |vx| <= vz - R = sp qy + cp radial for every yaw.
       vx is a unit-amplitude rotation of (qx,qz), amplitude h. */
    float x_need=-sp*q.y+h*hypotf(cp,kx);

    /* Vertical fit: ky |vy| <= vz - R. With t=radial in [-h,h],
       ky |cp qy - sp t| - cp t is piecewise linear in t, peaking at an
       endpoint or its single kink t0 = cp qy / sp. */
    float points[3]={-h,h};
    int count=2;
    if (fabsf(sp)>1e-12f) {
        float kink=cp*q.y/sp;
        if (kink>-h && kink<h) points[count++]=kink;
    }
    float largest=-INFINITY;
    for (int i=0;i<count;i++) {
        float t=points[i];
        largest=fmaxf(largest,ky*fabsf(cp*q.y-sp*t)-cp*t);
    }
    float y_need=-sp*q.y+largest;

    return fmaxf(near_plane,fmaxf(near_need,fmaxf(x_need,y_need)));
}

float turntable_min_radius(const Object *object,int width,int height,float zoom,float near_plane,float pitch) {
    Vec low,high,center;
    object_bounds(object,&low,&high);
    center=scale(add(low,high),.5f);
    float radius=near_plane;
    for (size_t i=0;i<object->mesh.count;i++)
        for (int j=0;j<3;j++) {
            Vec world=object_point(object,object->mesh.faces[i].v[j]);
            radius=fmaxf(radius,vertex_radius(subtract(world,center),width,height,zoom,near_plane,pitch));
        }
    return radius;
}
