#include "foundry.h"
#include <math.h>

Vec object_point(const Object *object,Vec local) {
    return add(rotate_y(scale(local,object->scale),object->angle),object->position);
}

Triangle object_face(const Object *object,Triangle local) {
    Triangle result;
    for (int i=0;i<3;i++) result.v[i]=object_point(object,local.v[i]);
    return result;
}

void object_bounds(const Object *object,Vec *low,Vec *high) {
    Vec lo={INFINITY,INFINITY,INFINITY}, hi={-INFINITY,-INFINITY,-INFINITY};
    for (size_t i=0;i<object->mesh.count;i++)
        for (int j=0;j<3;j++) {
            Vec v=object_point(object,object->mesh.faces[i].v[j]);
            lo=(Vec){fminf(lo.x,v.x),fminf(lo.y,v.y),fminf(lo.z,v.z)};
            hi=(Vec){fmaxf(hi.x,v.x),fmaxf(hi.y,v.y),fmaxf(hi.z,v.z)};
        }
    *low=lo; *high=hi;
}
