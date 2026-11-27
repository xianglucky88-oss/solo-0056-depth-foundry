#include "foundry.h"

float edge(PixelVertex a,PixelVertex b,float x,float y) {
    return (b.x-a.x)*(y-a.y)-(b.y-a.y)*(x-a.x);
}
