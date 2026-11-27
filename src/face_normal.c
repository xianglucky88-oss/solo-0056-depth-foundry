#include "foundry.h"

Vec face_normal(Triangle face) {
    return unit(cross(subtract(face.v[1],face.v[0]),subtract(face.v[2],face.v[0])));
}
