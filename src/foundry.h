#ifndef FOUNDRY_H
#define FOUNDRY_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct { float x,y,z; } Vec;
typedef struct { uint8_t r,g,b; } Color;
typedef struct { Vec v[3]; } Triangle;
typedef struct { float x,y, inv; } PixelVertex;
typedef struct { Triangle *faces; bool *open; size_t count, capacity; } Mesh;
typedef struct { Mesh mesh; Vec position; float angle, scale; Color color; const char *name; } Object;
typedef struct { Object objects[8]; size_t count; } Scene;
typedef struct { Vec eye, right, up, forward; float near, zoom; } Camera;
typedef struct { int width,height; uint8_t *rgb; float *depth; uint16_t *owner; Vec *world; int32_t *face; } Frame;
typedef enum { BEAUTY, DEPTH, NORMAL } Mode;
typedef struct { Triangle face; bool open; uint16_t owner; int32_t face_index; } ShadowPrimitive;
typedef struct { Vec low, high; uint32_t left, right, first, count; } ShadowNode;
typedef struct { ShadowPrimitive *primitives; size_t primitive_count; ShadowNode *nodes; size_t node_count, depth; } ShadowAccel;

Vec add(Vec a, Vec b);
Vec subtract(Vec a,Vec b);
Vec scale(Vec v,float value);
float dot(Vec a,Vec b);
Vec cross(Vec a,Vec b);
Vec unit(Vec v);
Vec rotate_y(Vec v,float angle);
Vec camera_space(Camera camera,Vec world);
Camera orbit(float yaw,float pitch,float radius,float zoom);
Triangle object_face(const Object *object,Triangle local);
Vec face_normal(Triangle triangle);
size_t clip_near_world(const Triangle *view,const Triangle *world,float near,Vec view_out[4],Vec world_out[4]);
PixelVertex project(const Frame *frame,Camera camera,Vec point);
float edge(PixelVertex a,PixelVertex b,float x,float y);
void rasterize(Frame *frame,const PixelVertex v[3],Color color,uint16_t id,const Triangle *world,int32_t face_index);
Color shade(Color base,Vec normal,Vec light);
Color shade_ambient(Color base);
Vec light_direction(float yaw,float pitch);
bool shadow_blocked(const ShadowAccel *accel,Vec point,Vec light,uint16_t owner,int32_t face);
Color encode_normal(Vec normal);
Color encode_depth(float depth);
bool frame_init(Frame *frame,int width,int height);
void frame_clear(Frame *frame);
void frame_destroy(Frame *frame);
void write_pixel(Frame *frame,size_t index,float inv,Color color,uint16_t id);
uint16_t pick_owner(const Frame *frame,int x,int y);
void highlight(Frame *frame,uint16_t selected);
void render(Frame *frame,const Scene *scene,const ShadowAccel *accel,Camera camera,Mode mode,uint16_t selected,bool shadows,Vec light);
void frame_grayscale(Frame *frame);
bool write_ppm(const Frame *frame,const char *path);
bool mesh_push(Mesh *mesh, Triangle triangle);
bool mesh_push_open(Mesh *mesh, Triangle triangle,bool open);
void mesh_destroy(Mesh *mesh);
bool mesh_cube(Mesh *mesh);
bool mesh_octahedron(Mesh *mesh);
bool mesh_floor(Mesh *mesh);
bool mesh_obj(Mesh *mesh,const char *path);
void shadow_accel_destroy(ShadowAccel *accel);
bool shadow_accel_build(ShadowAccel *accel,const Scene *scene);
void scene_destroy(Scene *scene);
bool sample_scene(Scene *scene);
bool scene_add_obj(Scene *scene,const char *path);
#endif
