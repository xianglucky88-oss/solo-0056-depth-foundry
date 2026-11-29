#include "foundry.h"

static const double EPS=1e-12;

static bool valid(const Scene *scene,size_t node,int axis) {
    return node<scene->count && scene->nodes[node].active && axis>=0 && axis<3;
}

/* Translation follows the selected object's current world axis; the subtree
   keeps its shape and moves rigidly with it. */
bool edit_translate(Scene *scene,size_t node,int axis,double delta) {
    if (!valid(scene,node,axis) || delta==0) return false;
    DVec direction=node_axis(scene,node,axis);
    if (dlen(direction)<=EPS) return false;
    Node *n=&scene->nodes[node];
    XForm shift={mat_identity(),dmul(direction,delta)};
    n->world=xform_mul(shift,n->world);
    if (n->parent<0) n->local=n->world;
    else n->local=xform_mul(xform_inverse(scene->nodes[n->parent].world),n->world);
    scene_update(scene);
    return true;
}

/* Rigid world-space rotation about the axis passing through the node origin. */
bool edit_rotate(Scene *scene,size_t node,int axis,double angle) {
    if (!valid(scene,node,axis) || angle==0) return false;
    DVec direction=node_axis(scene,node,axis);
    if (dlen(direction)<=EPS) return false;
    Node *n=&scene->nodes[node];
    DVec origin=n->world.t;
    Mat3 r=mat_rotation(direction,angle);
    /* p' = origin + R (p - origin): the axis through the origin is fixed. */
    Mat3 linear=mat_mul(r,n->world.a);
    DVec translation=dadd(origin,mat_apply(r,dsub(n->world.t,origin)));
    n->world=(XForm){linear,translation};
    if (n->parent<0) n->local=n->world;
    else n->local=xform_mul(xform_inverse(scene->nodes[n->parent].world),n->world);
    scene_update(scene);
    return true;
}

/* Single-axis scale: only the projection of positions relative to the origin
   onto the chosen current world axis changes by a positive multiplier.
   Components perpendicular to that axis are untouched. */
bool edit_scale_axis(Scene *scene,size_t node,int axis,double multiplier) {
    if (!valid(scene,node,axis) || multiplier<=0) return false;
    if (multiplier==1) return true;
    DVec direction=node_axis(scene,node,axis);
    if (dlen(direction)<=EPS) return false;
    Node *n=&scene->nodes[node];
    DVec origin=n->world.t;
    double u[3]={direction.x,direction.y,direction.z};
    /* p' = p + (k-1) * dot(p-origin, u) * u */
    double factor=multiplier-1;
    Mat3 s=mat_identity();
    for (int i=0;i<3;i++) for (int j=0;j<3;j++)
        s.m[i][j]+=factor*u[i]*u[j];
    Mat3 linear=mat_mul(s,n->world.a);
    DVec translation=dadd(origin,mat_apply(s,dsub(n->world.t,origin)));
    n->world=(XForm){linear,translation};
    if (n->parent<0) n->local=n->world;
    else n->local=xform_mul(xform_inverse(scene->nodes[n->parent].world),n->world);
    scene_update(scene);
    return true;
}
