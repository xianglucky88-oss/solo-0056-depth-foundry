#ifndef FOUNDRY_H
#define FOUNDRY_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct { float x,y,z; } Vec;
typedef struct { uint8_t r,g,b; } Color;
typedef struct { Vec v[3]; } Triangle;
typedef struct { float x,y, inv; } PixelVertex;
typedef struct { Triangle *faces; size_t count, capacity; } Mesh;
typedef struct { Mesh mesh; Vec position; float angle, scale, opacity; Color color; const char *name; } Object;
typedef struct { Object objects[8]; size_t count; } Scene;
typedef struct { Vec eye, right, up, forward; float near, zoom; } Camera;
typedef struct { float inv; Color color; uint16_t id; uint32_t order; int32_t next; } Fragment;
typedef enum { BEAUTY, DEPTH, NORMAL } Mode;
typedef struct { int width,height; uint8_t *rgb; float *depth; uint16_t *owner;
    int32_t *head; Fragment *layers; size_t layer_count, layer_capacity; uint32_t sequence;
    Mode last_mode; } Frame;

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
size_t clip_near(Triangle input,float near,Vec output[4]);
PixelVertex project(const Frame *frame,Camera camera,Vec point);
float edge(PixelVertex a,PixelVertex b,float x,float y);
void rasterize(Frame *frame,const PixelVertex v[3],Color color,uint16_t id);
void rasterize_layer(Frame *frame,const PixelVertex v[3],Color color,uint16_t id);
Color shade(Color base,Vec normal);
Color encode_normal(Vec normal);
Color encode_depth(float depth);
bool frame_init(Frame *frame,int width,int height);
void frame_clear(Frame *frame);
void frame_destroy(Frame *frame);
void write_pixel(Frame *frame,size_t index,float inv,Color color,uint16_t id);
void layer_push(Frame *frame,size_t index,float inv,Color color,uint16_t id);
size_t sorted_fragments(const Frame *frame,size_t pixel,Fragment **out);
bool fragment_opaque(const Scene *scene,const Fragment *fragment);
size_t visible_owners(const Frame *frame,const Scene *scene,int x,int y,uint16_t *owners,size_t capacity);
uint16_t pick_owner(const Frame *frame,const Scene *scene,int x,int y);
uint16_t pierce_owner(const Frame *frame,const Scene *scene,int x,int y,uint16_t current);
void highlight(Frame *frame,const Scene *scene,uint16_t selected);
void render(Frame *frame,const Scene *scene,Camera camera,Mode mode,uint16_t selected);
void frame_grayscale(Frame *frame);
bool write_ppm(const Frame *frame,const char *path);
bool mesh_push(Mesh *mesh, Triangle triangle);
void mesh_destroy(Mesh *mesh);
bool mesh_cube(Mesh *mesh);
bool mesh_octahedron(Mesh *mesh);
bool mesh_floor(Mesh *mesh);
bool mesh_obj(Mesh *mesh,const char *path);
void scene_destroy(Scene *scene);
bool sample_scene(Scene *scene);
bool scene_add_obj(Scene *scene,const char *path);
#endif
