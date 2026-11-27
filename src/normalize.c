#include "foundry.h"
#include <math.h>

Vec unit(Vec v) {
    float length=sqrtf(dot(v,v));
    return length>0 ? scale(v,1/length) : (Vec){0,0,0};
}
