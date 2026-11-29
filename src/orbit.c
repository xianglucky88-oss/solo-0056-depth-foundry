#include "foundry.h"
#include <math.h>

Camera orbit_about(Vec target,float yaw,float pitch,float radius,float zoom) {
    Vec position=scale((Vec){cosf(pitch)*sinf(yaw),sinf(pitch),cosf(pitch)*cosf(yaw)},radius);
    Vec eye=add(target,position), forward=unit(subtract(target,eye));
    Vec right=cross(forward,(Vec){0,1,0});
    if (dot(right,right)<1e-12f) right=(Vec){cosf(yaw),0,-sinf(yaw)};
    right=unit(right);
    return (Camera){eye,right,cross(right,forward),forward,.2f,zoom};
}

Camera orbit(float yaw,float pitch,float radius,float zoom) {
    return orbit_about((Vec){0,.65f,0},yaw,pitch,radius,zoom);
}
