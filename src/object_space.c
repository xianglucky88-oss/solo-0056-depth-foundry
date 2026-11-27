#include "foundry.h"

Triangle object_face(const Object *object,Triangle local) {
    Triangle result;
    for (int i=0;i<3;i++) result.v[i]=add(rotate_y(scale(local.v[i],object->scale),object->angle),object->position);
    return result;
}
