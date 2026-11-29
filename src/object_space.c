#include "foundry.h"

void node_world_face_d(const Scene *scene,size_t node,size_t face,DVec out[3]) {
    const Node *n=&scene->nodes[node];
    Triangle local=n->mesh.faces[face];
    for (int i=0;i<3;i++)
        out[i]=xform_point(n->world,dvec_of(local.v[i]));
}

Triangle node_world_face(const Scene *scene,size_t node,size_t face) {
    DVec d[3];
    node_world_face_d(scene,node,face,d);
    Triangle result;
    for (int i=0;i<3;i++) result.v[i]=fvec(d[i]);
    return result;
}
