#include "foundry.h"

static void draw_object(Frame *frame,const Object *object,Camera camera,Mode mode,uint16_t id) {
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

static void draw_measurement(Frame *frame,Camera camera,const Measurement *measure) {
    const Color path_color={255,92,203};
    const Color point0={90,220,255};
    const Color point1={255,196,84};
    if (measure->reachable)
        for (size_t i=1;i<measure->path_count;i++)
            overlay_line(frame,camera,measure->path[i-1],measure->path[i],path_color);
    if (measure->points[0].set) overlay_marker(frame,camera,measure->points[0].world,point0);
    if (measure->points[1].set) overlay_marker(frame,camera,measure->points[1].world,point1);
}

void render(Frame *frame,const Scene *scene,Camera camera,Mode mode,uint16_t selected) {
    render_measured(frame,scene,camera,mode,selected,NULL);
}

void render_measured(Frame *frame,const Scene *scene,Camera camera,Mode mode,uint16_t selected,
                     const Measurement *measure) {
    frame_clear(frame);
    for (size_t i=0;i<scene->count;i++) draw_object(frame,&scene->objects[i],camera,mode,(uint16_t)(i+1));
    if (mode==DEPTH) frame_grayscale(frame);
    highlight(frame,selected);
    if (measure) draw_measurement(frame,camera,measure);
}
