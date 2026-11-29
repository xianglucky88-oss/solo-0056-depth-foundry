#include "foundry.h"

static void draw_node(Frame *frame,const Scene *scene,size_t index,Camera camera,
                      Mode mode,uint16_t id) {
    const Node *object=&scene->nodes[index];
    for (size_t i=0;i<object->mesh.count;i++) {
        Triangle world=node_world_face(scene,index,i);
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

void render(Frame *frame,const Scene *scene,Camera camera,Mode mode,uint16_t selected) {
    frame_clear(frame);
    for (size_t i=0;i<scene->count;i++)
        if (scene->nodes[i].active) draw_node(frame,scene,i,camera,mode,(uint16_t)(i+1));
    if (mode==DEPTH) frame_grayscale(frame);
    highlight(frame,selected);
}
