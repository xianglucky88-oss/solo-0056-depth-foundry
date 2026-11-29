#include "foundry.h"
#include <stdlib.h>

/* 把物体的局部三角面烘焙成世界空间网格，供剖切裁剪和截面环共用 */
static bool build_world_mesh(const Object *object,Mesh *world) {
    for (size_t i=0;i<object->mesh.count;i++) {
        if (!mesh_push(world,object_face(object,object->mesh.faces[i]))) {
            mesh_destroy(world);
            return false;
        }
    }
    return true;
}

static void draw_surface(Frame *frame,Camera camera,const Vec *polygon,size_t count,
                         Color color,uint16_t id) {
    PixelVertex origin=project(frame,camera,polygon[0]);
    for (size_t j=1;j+1<count;j++) {
        PixelVertex tri[3]={origin,project(frame,camera,polygon[j]),project(frame,camera,polygon[j+1])};
        rasterize(frame,tri,color,id);
    }
}

static void draw_object_clipped(Frame *frame,const Object *object,Camera camera,Mode mode,
                                uint16_t id,ClipPlane plane) {
    Mesh world={0};
    if (!build_world_mesh(object,&world)) return;
    Loops loops;
    section_loops(&world,plane,&loops);
    for (size_t i=0;i<world.count;i++) {
        Triangle tri=world.faces[i];
        Vec normal=face_normal(tri);
        if (dot(normal,subtract(camera.eye,tri.v[0]))<=0) continue;
        Color color=mode==NORMAL ? encode_normal(normal) : shade(object->color,normal);
        /* 世界空间剖切面裁剪：切除指定一侧，贴在面上的顶点保留 */
        Vec kept[8];
        size_t kept_count=clip_plane_polygon(tri.v,3,plane,kept);
        if (kept_count<3) continue;
        Vec view[8], polygon[8];
        for (size_t k=0;k<kept_count;k++) view[k]=camera_space(camera,kept[k]);
        size_t count=0;
        for (size_t k=0;k<kept_count;k++) {
            Vec a=view[k], b=view[(k+1)%kept_count];
            bool a_in=a.z>=camera.near, b_in=b.z>=camera.near;
            if (a_in) polygon[count++]=a;
            if (a_in!=b_in) {
                float t=(camera.near-a.z)/(b.z-a.z);
                Vec hit=add(a,scale(subtract(b,a),t));
                hit.z=camera.near;
                polygon[count++]=hit;
            }
        }
        if (count>=3) draw_surface(frame,camera,polygon,count,color,id);
    }
    /* 截面在所有原表面之后写入，自身仍走深度测试，被挡住不会透出 */
    draw_cap_pixels(frame,&loops,plane,camera,object->color,id,mode);
    loops_destroy(&loops);
    mesh_destroy(&world);
}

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
        draw_surface(frame,camera,polygon,count,color,id);
    }
}

void render(Frame *frame,const Scene *scene,Camera camera,Mode mode,uint16_t selected,ClipPlane plane) {
    frame_clear(frame);
    if (plane.active) draw_plane_helper(frame,plane,camera);
    for (size_t i=0;i<scene->count;i++) {
        uint16_t id=(uint16_t)(i+1);
        if (plane.active) draw_object_clipped(frame,&scene->objects[i],camera,mode,id,plane);
        else draw_object(frame,&scene->objects[i],camera,mode,id);
    }
    if (mode==DEPTH) frame_grayscale(frame);
    highlight(frame,selected);
}
