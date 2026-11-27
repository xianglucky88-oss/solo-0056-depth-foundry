#include "foundry.h"

Vec camera_space(Camera camera,Vec world) {
    Vec direction=subtract(world,camera.eye);
    return (Vec){dot(direction,camera.right),dot(direction,camera.up),dot(direction,camera.forward)};
}
