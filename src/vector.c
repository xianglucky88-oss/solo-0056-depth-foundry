#include "foundry.h"

Vec add(Vec a,Vec b) { return (Vec){a.x+b.x,a.y+b.y,a.z+b.z}; }
Vec subtract(Vec a,Vec b) { return (Vec){a.x-b.x,a.y-b.y,a.z-b.z}; }
Vec scale(Vec v,float size) { return (Vec){v.x*size,v.y*size,v.z*size}; }
float dot(Vec a,Vec b) { return a.x*b.x+a.y*b.y+a.z*b.z; }
Vec cross(Vec a,Vec b) { return (Vec){a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x}; }
