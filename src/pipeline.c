#include "foundry.h"
#include "render_cancel.h"

bool render_cancelled(const struct RenderCancel *cancel) {
    if (!cancel) return false;
    return atomic_load_explicit(&cancel->active, memory_order_acquire)
        != atomic_load_explicit(&cancel->generation, memory_order_acquire);
}
static void draw_object(Frame *frame,const Object *object,Camera camera,Mode mode,uint16_t id,const struct RenderCancel *cancel) {
    for (size_t i=0;i<object->mesh.count;i++) {
        if (render_cancelled(cancel)) return;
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

void render_cancellable(Frame *frame,const Scene *scene,Camera camera,Mode mode,uint16_t selected,const struct RenderCancel *cancel) {
    frame_clear(frame);
    for (size_t i=0;i<scene->count;i++) {
        if (render_cancelled(cancel)) return;
        draw_object(frame,&scene->objects[i],camera,mode,(uint16_t)(i+1),cancel);
    }
    if (render_cancelled(cancel)) return;
    if (mode==DEPTH) frame_grayscale(frame);
    highlight(frame,selected);
}

void render(Frame *frame,const Scene *scene,Camera camera,Mode mode,uint16_t selected) {
    render_cancellable(frame,scene,camera,mode,selected,NULL);
}
