#include "foundry.h"
#include <math.h>

Triangle object_face(const Object *object,Triangle local) {
    Triangle result;
    for (int i=0;i<3;i++) result.v[i]=object_to_world(object,local.v[i]);
    return result;
}

Vec object_to_world(const Object *object,Vec local) {
    return add(rotate_y(scale(local,object->scale),object->angle),object->position);
}

Vec world_to_local(const Object *object,Vec world) {
    /* 平移的逆，再绕 Y 反向旋转，最后缩回；与 object_to_world 严格互逆 */
    Vec moved=subtract(world,object->position);
    float c=cosf(object->angle), s=sinf(object->angle);
    Vec rotated={c*moved.x-s*moved.z, moved.y, s*moved.x+c*moved.z};
    return scale(rotated,1/object->scale);
}
