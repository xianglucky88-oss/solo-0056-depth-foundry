#include "foundry.h"
#include <stdlib.h>

static void draw_nearest(Frame *frame,const Object *object,Camera camera,Mode mode,uint16_t id) {
    for (size_t i=0;i<object->mesh.count;i++) {
        Triangle world=object_face(object,object->mesh.faces[i]);
        Vec normal=face_normal(world);
        if (dot(normal,subtract(camera.eye,world.v[0]))<=0) continue;
        Color color=mode==NORMAL ? encode_normal(normal) : shade(object->color,normal);
        Triangle view;
        for (int j=0;j<3;j++) view.v[j]=camera_space(camera,world.v[j]);
        Vec polygon[4];
        size_t count=clip_near(view,camera.near,polygon);
        if (count<3) continue;
        PixelVertex origin=project(frame,camera,polygon[0]);
        for (size_t j=1;j+1<count;j++) {
            PixelVertex tri[3]={origin,project(frame,camera,polygon[j]),project(frame,camera,polygon[j+1])};
            rasterize(frame,tri,color,id);
        }
    }
}

static void draw_layers(Frame *frame,const Object *object,Camera camera,uint16_t id) {
    bool see_through=object->opacity<1.0f;
    if (object->opacity<=0.0f) return;
    for (size_t i=0;i<object->mesh.count;i++) {
        Triangle world=object_face(object,object->mesh.faces[i]);
        Vec normal=face_normal(world);
        bool front=dot(normal,subtract(camera.eye,world.v[0]))>0;
        if (!front && !see_through) continue;
        if (!front) normal=scale(normal,-1);
        Color color=shade(object->color,normal);
        Triangle view;
        for (int j=0;j<3;j++) view.v[j]=camera_space(camera,world.v[j]);
        Vec polygon[4];
        size_t count=clip_near(view,camera.near,polygon);
        if (count<3) continue;
        PixelVertex origin=project(frame,camera,polygon[0]);
        for (size_t j=1;j+1<count;j++) {
            PixelVertex tri[3]={origin,project(frame,camera,polygon[j]),project(frame,camera,polygon[j+1])};
            rasterize_layer(frame,tri,color,id);
        }
    }
}

static void resolve_pixel(Frame *frame,const Scene *scene,size_t pixel) {
    if (frame->head[pixel]<0) return;
    Fragment *items;
    size_t count=sorted_fragments(frame,pixel,&items);
    if (!items) return;
    size_t visible=count;
    for (size_t k=0;k<count;k++) {
        if (fragment_opaque(scene,&items[k])) { visible=k+1; break; }
    }
    if (visible) {
        const Fragment *front=&items[0];
        frame->depth[pixel]=front->inv;
        frame->owner[pixel]=front->id;
        /* front-to-back "over" compositing; visible already stops at the first opaque layer */
        float transmittance=1.0f;
        float r=0,g=0,b=0;
        for (size_t k=0;k<visible;k++) {
            const Fragment *f=&items[k];
            float opacity=scene->objects[f->id-1].opacity;
            float a=opacity*transmittance;
            r+=f->color.r*a;
            g+=f->color.g*a;
            b+=f->color.b*a;
            transmittance*=1-opacity;
        }
        uint8_t *rgb=&frame->rgb[pixel*3];
        rgb[0]=(uint8_t)(r+.5f); rgb[1]=(uint8_t)(g+.5f); rgb[2]=(uint8_t)(b+.5f);
    }
    free(items);
}

void render(Frame *frame,const Scene *scene,Camera camera,Mode mode,uint16_t selected) {
    frame_clear(frame);
    frame->last_mode=mode;
    if (mode==BEAUTY) {
        for (size_t i=0;i<scene->count;i++) draw_layers(frame,&scene->objects[i],camera,(uint16_t)(i+1));
        for (size_t p=0;p<(size_t)frame->width*frame->height;p++) resolve_pixel(frame,scene,p);
    } else {
        for (size_t i=0;i<scene->count;i++) draw_nearest(frame,&scene->objects[i],camera,mode,(uint16_t)(i+1));
        if (mode==DEPTH) frame_grayscale(frame);
    }
    highlight(frame,scene,selected);
}
