#include "foundry.h"
#include <math.h>

#define AMBIENT .37f

Color shade_ambient(Color base) {
    return (Color){(uint8_t)(base.r*AMBIENT),(uint8_t)(base.g*AMBIENT),(uint8_t)(base.b*AMBIENT)};
}

Color shade(Color base,Vec normal,Vec light) {
    float level=AMBIENT+(1-AMBIENT)*fmaxf(0,dot(light,normal));
    return (Color){(uint8_t)(base.r*level),(uint8_t)(base.g*level),(uint8_t)(base.b*level)};
}

Vec light_direction(float yaw,float pitch) {
    return unit((Vec){cosf(pitch)*sinf(yaw),sinf(pitch),cosf(pitch)*cosf(yaw)});
}
