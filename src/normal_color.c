#include "foundry.h"
#include <math.h>

static uint8_t component(float value) { return (uint8_t)roundf(fmaxf(0,fminf(1,value*.5f+.5f))*255); }
Color encode_normal(Vec n) { return (Color){component(n.x),component(n.y),component(n.z)}; }
