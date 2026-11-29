#include "foundry.h"
#include <math.h>

/* 切面二维正交基组，用于把交线段收集成截面环 */
void plane_basis(Vec normal,Vec *axis_u,Vec *axis_v) {
    Vec reference=fabsf(normal.y)<.9f ? (Vec){0,1,0} : (Vec){1,0,0};
    Vec u=unit(cross(reference,normal));
    if (axis_u) *axis_u=u;
    if (axis_v) *axis_v=unit(cross(normal,u));
}

float plane_distance(ClipPlane plane,Vec point) {
    return dot(subtract(point,plane.point),plane.normal);
}

/* normal 指向被切除的一侧；flip 后保留另一侧。EPS 内的点视为贴在面上保留 */
bool plane_kept(ClipPlane plane,Vec point) {
    float d=plane_distance(plane,point);
    return plane.flip ? d>=-1e-6f : d<=1e-6f;
}

static Vec plane_intersect(Vec a,Vec b,ClipPlane plane) {
    float sa=plane_distance(plane,a), sb=plane_distance(plane,b);
    float t=sa/(sa-sb);
    Vec p=add(a,scale(subtract(b,a),t));
    /* 吸附到切面，消除浮点漂移，保证截面顶点严格共面 */
    p=subtract(p,scale(plane.normal,plane_distance(plane,p)));
    return p;
}

/* 单平面 Sutherland-Hodgman，输入三角面（count=3），输出最多 4 个顶点 */
size_t clip_plane_polygon(const Vec *input,size_t count,ClipPlane plane,Vec output[8]) {
    size_t out=0;
    if (count<3) return 0;
    for (size_t i=0;i<count;i++) {
        Vec a=input[i], b=input[(i+1)%count];
        bool a_in=plane_kept(plane,a), b_in=plane_kept(plane,b);
        if (a_in) {
            if (out<8) output[out++]=a;
            if (!b_in) { Vec p=plane_intersect(a,b,plane); if (out<8) output[out++]=p; }
        } else if (b_in) {
            Vec p=plane_intersect(a,b,plane);
            if (out<8) output[out++]=p;
        }
    }
    return out;
}
