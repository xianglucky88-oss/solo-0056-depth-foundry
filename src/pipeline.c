#include "foundry.h"

static void draw_object(Frame *frame,const Object *object,Camera camera,Mode mode,uint16_t id,Vec light) {
    for (int32_t i=0;i<(int32_t)object->mesh.count;i++) {
        Triangle world=object_face(object,object->mesh.faces[i]);
        Vec normal=face_normal(world);
        if (dot(normal,subtract(camera.eye,world.v[0]))<=0) continue;
        Color color=mode==NORMAL ? encode_normal(normal) : shade(object->color,normal,light);
        Triangle view;
        for (int j=0;j<3;j++) view.v[j]=camera_space(camera,world.v[j]);
        Vec polygon[4], world_polygon[4];
        size_t count=clip_near_world(&view,&world,camera.near,polygon,world_polygon);
        if (count<3) continue;
        PixelVertex origin=project(frame,camera,polygon[0]);
        for (size_t j=1;j+1<count;j++) {
            PixelVertex tri[3]={origin,project(frame,camera,polygon[j]),project(frame,camera,polygon[j+1])};
            Triangle clipped_world={{world_polygon[0],world_polygon[j],world_polygon[j+1]}};
            rasterize(frame,tri,color,id,&clipped_world,i);
        }
    }
}

static void apply_shadows(Frame *frame,const Scene *scene,const ShadowAccel *accel,Vec light) {
    size_t count=(size_t)frame->width*frame->height;
    for (size_t i=0;i<count;i++) {
        uint16_t owner=frame->owner[i];
        if (!owner) continue;
        if (!shadow_blocked(accel,frame->world[i],light,owner,frame->face[i])) continue;
        Color ambient=shade_ambient(scene->objects[owner-1].color);
        frame->rgb[3*i]=ambient.r;
        frame->rgb[3*i+1]=ambient.g;
        frame->rgb[3*i+2]=ambient.b;
    }
}

void render(Frame *frame,const Scene *scene,const ShadowAccel *accel,Camera camera,Mode mode,uint16_t selected,bool shadows,Vec light) {
    frame_clear(frame);
    for (size_t i=0;i<scene->count;i++) draw_object(frame,&scene->objects[i],camera,mode,(uint16_t)(i+1),light);
    if (shadows && mode==BEAUTY) apply_shadows(frame,scene,accel,light);
    if (mode==DEPTH) frame_grayscale(frame);
    highlight(frame,selected);
}
