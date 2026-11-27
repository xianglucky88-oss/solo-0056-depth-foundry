#include "foundry.h"
#include <math.h>

Color shade(Color base,Vec normal) {
    const Vec light={-.424264f,.848528f,.318198f};
    float level=.37f+.63f*fmaxf(0,dot(light,normal));
    return (Color){(uint8_t)(base.r*level),(uint8_t)(base.g*level),(uint8_t)(base.b*level)};
}
