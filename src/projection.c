#include "foundry.h"

PixelVertex project(const Frame *frame,Camera camera,Vec p) {
    float inv=1/p.z, factor=frame->height*.5f*camera.zoom*inv;
    return (PixelVertex){frame->width*.5f+p.x*factor,frame->height*.5f-p.y*factor,inv};
}
