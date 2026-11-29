#include "foundry.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/*
 * Depth reference plate.
 *
 * A plate stores, per pixel of the captured frame, the lit color together with
 * the inverse view-space depth of the surface that owned the pixel. Empty
 * (background) pixels stay fully transparent and carry no depth. The capture
 * camera is embedded so the plate can be reopened in another scene without the
 * original OBJ files.
 *
 * When composited, every valid pixel becomes one small quad whose four corners
 * sit at the pixel's four boundary points on the plane z = 1/inv, i.e. a face
 * parallel to the capture image. The quads share the render path with the live
 * mesh: back-face cull (visible from the capture side only), near clipping, and
 * inverse-depth comparison. Coverage follows the rasterizer's half-open rule,
 * so a pixel owns its left and top edges but never its right or bottom edge;
 * between a near and a far neighboring pixel the depth difference leaves a real
 * gap through which the live scene remains visible.
 */

#define PLATE_MAGIC "DFNDPLTE"
#define PLATE_VERSION 1u

typedef struct {
    char magic[8];
    uint32_t version;
    int32_t width, height;
    float eye[3], right[3], up[3], forward[3], near, zoom;
    float yaw, pitch, radius;
} PlateHeader;

typedef struct { uint8_t r, g, b, a; float inv; } PlatePixel;

static float vec_at(Vec v,int axis) {
    return axis==0 ? v.x : axis==1 ? v.y : v.z;
}

void plate_destroy(Plate *plate) {
    free(plate->rgba);
    free(plate->inv);
    *plate=(Plate){0};
}

static bool plate_alloc(Plate *plate,int width,int height) {
    if (width<1 || height<1 || width>PLATE_LIMIT || height>PLATE_LIMIT) return false;
    size_t count=(size_t)width*height;
    if (count>SIZE_MAX/4) return false;
    plate->rgba=calloc(count,4);
    plate->inv=calloc(count,sizeof(float));
    if (plate->rgba && plate->inv) {
        plate->width=width;
        plate->height=height;
        return true;
    }
    plate_destroy(plate);
    return false;
}

bool plate_capture(Plate *plate,const Frame *frame,float yaw,float pitch,float radius) {
    *plate=(Plate){0};
    if (frame->width>PLATE_LIMIT || frame->height>PLATE_LIMIT) return false;
    if (!plate_alloc(plate,frame->width,frame->height)) return false;
    size_t count=(size_t)frame->width*frame->height;
    for (size_t i=0;i<count;i++) {
        if (frame->owner[i]==0 || !(frame->depth[i]>0)) continue; /* grid pixels only */
        plate->rgba[4*i]=frame->rgb[3*i];
        plate->rgba[4*i+1]=frame->rgb[3*i+1];
        plate->rgba[4*i+2]=frame->rgb[3*i+2];
        plate->rgba[4*i+3]=255;
        plate->inv[i]=frame->depth[i];
    }
    plate->camera=orbit(yaw,pitch,radius,1.6f);
    plate->yaw=yaw; plate->pitch=pitch; plate->radius=radius; plate->zoom=1.6f;
    return true;
}

bool plate_write(const Plate *plate,const char *path) {
    if (plate->width<1 || plate->height<1
        || plate->width>PLATE_LIMIT || plate->height>PLATE_LIMIT) return false;
    FILE *file=fopen(path,"wb");
    if (!file) return false;
    PlateHeader header={
        .magic=PLATE_MAGIC,.version=PLATE_VERSION,
        .width=plate->width,.height=plate->height,
        .near=plate->camera.near,.zoom=plate->camera.zoom,
        .yaw=plate->yaw,.pitch=plate->pitch,.radius=plate->radius
    };
    memcpy(header.magic,PLATE_MAGIC,sizeof(header.magic));
    for (int i=0;i<3;i++) {
        header.eye[i]=vec_at(plate->camera.eye,i);
        header.right[i]=vec_at(plate->camera.right,i);
        header.up[i]=vec_at(plate->camera.up,i);
        header.forward[i]=vec_at(plate->camera.forward,i);
    }
    bool okay=fwrite(&header,sizeof(header),1,file)==1;
    size_t count=(size_t)plate->width*plate->height;
    for (size_t i=0;okay && i<count;i++) {
        PlatePixel pixel={
            plate->rgba[4*i],plate->rgba[4*i+1],plate->rgba[4*i+2],plate->rgba[4*i+3],
            plate->inv[i]
        };
        okay=fwrite(&pixel,sizeof(pixel),1,file)==1;
    }
    return fclose(file)==0 && okay;
}

static bool finite_vec(Vec v) {
    return isfinite(v.x) && isfinite(v.y) && isfinite(v.z);
}

bool plate_read(Plate *plate,const char *path) {
    FILE *file=fopen(path,"rb");
    if (!file) return false;
    PlateHeader header;
    Plate scratch={0};
    bool okay=fread(&header,sizeof(header),1,file)==1;
    size_t count=0;
    if (okay) {
        okay=memcmp(header.magic,PLATE_MAGIC,sizeof(header.magic))==0
            && header.version==PLATE_VERSION
            && header.width>=1 && header.height>=1
            && header.width<=PLATE_LIMIT && header.height<=PLATE_LIMIT
            && isfinite(header.near) && header.near>0
            && isfinite(header.zoom) && header.zoom>0
            && isfinite(header.yaw) && isfinite(header.pitch) && isfinite(header.radius)
            && finite_vec((Vec){header.eye[0],header.eye[1],header.eye[2]})
            && finite_vec((Vec){header.right[0],header.right[1],header.right[2]})
            && finite_vec((Vec){header.up[0],header.up[1],header.up[2]})
            && finite_vec((Vec){header.forward[0],header.forward[1],header.forward[2]});
        if (okay) {
            count=(size_t)header.width*header.height;
            okay=plate_alloc(&scratch,header.width,header.height);
        }
        if (okay) {
            for (size_t i=0;okay && i<count;i++) {
                PlatePixel pixel;
                if (fread(&pixel,sizeof(pixel),1,file)!=1) { okay=false; break; }
                bool empty=pixel.a==0 && pixel.inv==0;
                bool filled=pixel.a==255 && isfinite(pixel.inv) && pixel.inv>0;
                if (!(empty||filled)) { okay=false; break; }
                scratch.rgba[4*i]=pixel.r;
                scratch.rgba[4*i+1]=pixel.g;
                scratch.rgba[4*i+2]=pixel.b;
                scratch.rgba[4*i+3]=pixel.a;
                scratch.inv[i]=pixel.inv;
            }
            /* Truncated files are shorter; trailing bytes make it longer. */
            if (okay) {
                long position=ftell(file);
                okay=fgetc(file)==EOF && position>=0
                    && (size_t)position==sizeof(PlateHeader)+count*sizeof(PlatePixel);
            }
        }
    }
    fclose(file);
    if (!okay) { plate_destroy(&scratch); return false; }
    scratch.camera=(Camera){
        .eye={header.eye[0],header.eye[1],header.eye[2]},
        .right={header.right[0],header.right[1],header.right[2]},
        .up={header.up[0],header.up[1],header.up[2]},
        .forward={header.forward[0],header.forward[1],header.forward[2]},
        .near=header.near,.zoom=header.zoom
    };
    scratch.yaw=header.yaw; scratch.pitch=header.pitch;
    scratch.radius=header.radius; scratch.zoom=header.zoom;
    /* Only touch the caller's plate once the whole file is validated, so a
       failed open never destroys the currently loaded plate or scene. */
    *plate=scratch;
    return true;
}

/* View-space point on the plane z = 1/inv at one corner of pixel (x,y).
   Inverts project(): sx = W/2 + view.x*factor, sy = H/2 - view.y*factor. */
static Vec corner_point(const Plate *plate,int x,int y,float inv) {
    float z=1/inv, factor=plate->height*.5f*plate->camera.zoom*inv;
    float view_x=(x-plate->width*.5f)/factor;
    float view_y=(plate->height*.5f-y)/factor;
    return (Vec){view_x, view_y, z};
}

static Vec to_world(const Camera *camera,Vec view) {
    return add(camera->eye,add(scale(camera->right,view.x),
                               add(scale(camera->up,view.y),scale(camera->forward,view.z))));
}

void plate_composite(Frame *frame,const Plate *plate,Camera camera,uint16_t plate_owner) {
    const Camera *cap=&plate->camera;
    for (int y=0;y<plate->height;y++) {
        for (int x=0;x<plate->width;x++) {
            size_t i=(size_t)y*plate->width+x;
            float inv=plate->inv[i];
            if (!(inv>0)) continue;                 /* empty pixel: no coverage */
            Color color={plate->rgba[4*i],plate->rgba[4*i+1],plate->rgba[4*i+2]};
            /* Corners use integer boundaries, so left/top edges are included
               and right/bottom edges belong to the neighboring pixel instead. */
            Vec world[4];
            int cx[2]={x,x+1}, cy[2]={y,y+1};
            for (int k=0;k<4;k++)
                world[k]=to_world(cap,corner_point(plate,cx[k&1],cy[k>>1],inv));
            /* Corner order: 0=top-left, 1=top-right, 2=bottom-left,
               3=bottom-right. The two triangles share the TL-BR diagonal and
               are both counter-clockwise on the capture screen. Front/back is
               decided from the projected (unclipped) screen winding: the plate
               faces the capture camera, and from behind the winding reverses
               and the triangles are culled. */
            Vec view[4];
            for (int k=0;k<4;k++) view[k]=camera_space(camera,world[k]);
            int orders[2][3]={{0,1,3},{0,3,2}};
            for (int t=0;t<2;t++) {
                int *idx=orders[t];
                PixelVertex screen[3]={
                    project(frame,camera,view[idx[0]]),
                    project(frame,camera,view[idx[1]]),
                    project(frame,camera,view[idx[2]])
                };
                float dx1=screen[1].x-screen[0].x, dy1=screen[1].y-screen[0].y;
                float dx2=screen[2].x-screen[0].x, dy2=screen[2].y-screen[0].y;
                if (dx1*dy2-dy1*dx2<=0) continue;       /* back-facing plate */
                Vec polygon[4];
                size_t count=clip_near((Triangle){{view[idx[0]],view[idx[1]],view[idx[2]]}},
                                       camera.near,polygon);
                if (count<3) continue;
                PixelVertex origin=project(frame,camera,polygon[0]);
                for (size_t j=1;j+1<count;j++) {
                    PixelVertex tri[3]={origin,project(frame,camera,polygon[j]),
                                        project(frame,camera,polygon[j+1])};
                    /* constant depth: this whole quad sits on z = 1/inv */
                    rasterize_flat(frame,tri,inv,color,plate_owner,write_pixel_plate);
                }
            }
        }
    }
}
