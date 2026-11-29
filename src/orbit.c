#include "foundry.h"
#include <math.h>

Camera orbit(double yaw,double pitch,double radius,double zoom) {
    Vec target={0,.65f,0};
    Vec position={(float)(cos(pitch)*sin(yaw)*radius),
                  (float)(sin(pitch)*radius),
                  (float)(cos(pitch)*cos(yaw)*radius)};
    Vec eye=add(target,position);
    Vec forward=unit(subtract(target,eye));
    Vec right=unit(cross(forward,(Vec){0,1,0}));
    return (Camera){eye,right,cross(right,forward),forward,.2f,(float)zoom};
}
