#include "foundry.h"
#include <stdio.h>

bool write_ppm(const Frame *frame,const char *path) {
    FILE *file=fopen(path,"wb");
    if (!file) return false;
    size_t count=(size_t)frame->width*frame->height;
    bool okay=fprintf(file,"P6\n%d %d\n255\n",frame->width,frame->height)>0 && fwrite(frame->rgb,3,count,file)==count;
    return fclose(file)==0 && okay;
}
