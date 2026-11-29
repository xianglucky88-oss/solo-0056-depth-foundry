#include "foundry.h"
#include <math.h>

Camera orbit(float yaw,float pitch,float radius,float zoom) {
    Vec target={0,.65f,0};
    Vec position=scale((Vec){cosf(pitch)*sinf(yaw),sinf(pitch),cosf(pitch)*cosf(yaw)},radius);
    Vec eye=add(target,position), forward=unit(subtract(target,eye));
    Vec right=unit(cross(forward,(Vec){0,1,0}));
    return (Camera){eye,right,cross(right,forward),forward,.2f,zoom,false,0};
}
