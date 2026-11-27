#include "foundry.h"
#include <math.h>

Vec rotate_y(Vec v,float angle) {
    float c=cosf(angle), s=sinf(angle);
    return (Vec){c*v.x+s*v.z,v.y,-s*v.x+c*v.z};
}
