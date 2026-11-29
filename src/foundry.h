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
typedef struct { Mesh mesh; Vec position; float angle, scale; Color color; const char *name; } Object;
typedef struct { Object objects[8]; size_t count; } Scene;
typedef struct { Vec eye, right, up, forward; float near, zoom; } Camera;
typedef struct { int width,height; uint8_t *rgb; float *depth; uint16_t *owner; uint8_t *cap; } Frame;
typedef enum { BEAUTY, DEPTH, NORMAL } Mode;
/* 剖切面：normal 指向被切除的一侧，point 为面上一点，flip 反转保留侧 */
typedef struct { Vec point, normal; bool active, flip; } ClipPlane;
typedef struct { Vec *points; size_t count; } Loop;
typedef struct { Loop *loops; size_t count, capacity; } Loops;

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
void plane_basis(Vec normal,Vec *axis_u,Vec *axis_v);
float plane_distance(ClipPlane plane,Vec point);
bool plane_kept(ClipPlane plane,Vec point);
size_t clip_plane_polygon(const Vec *input,size_t count,ClipPlane plane,Vec output[8]);
size_t clip_near(Triangle input,float near,Vec output[4]);
void section_loops(const Mesh *mesh,ClipPlane plane,Loops *out);
void loops_destroy(Loops *loops);
void draw_cap_pixels(Frame *frame,const Loops *loops,ClipPlane plane,Camera camera,Color base,uint16_t id,Mode mode);
void draw_plane_helper(Frame *frame,ClipPlane plane,Camera camera);
PixelVertex project(const Frame *frame,Camera camera,Vec point);
float edge(PixelVertex a,PixelVertex b,float x,float y);
void rasterize(Frame *frame,const PixelVertex v[3],Color color,uint16_t id);
Color shade(Color base,Vec normal);
Color encode_normal(Vec normal);
Color encode_depth(float depth);
bool frame_init(Frame *frame,int width,int height);
void frame_clear(Frame *frame);
void frame_destroy(Frame *frame);
void write_pixel(Frame *frame,size_t index,float inv,Color color,uint16_t id);
uint16_t pick_owner(const Frame *frame,int x,int y);
bool pick_cap(const Frame *frame,int x,int y);
void highlight(Frame *frame,uint16_t selected);
void render(Frame *frame,const Scene *scene,Camera camera,Mode mode,uint16_t selected,ClipPlane plane);
void frame_grayscale(Frame *frame);
bool write_ppm(const Frame *frame,const char *path);
bool mesh_push(Mesh *mesh, Triangle triangle);
void mesh_destroy(Mesh *mesh);
bool mesh_cube(Mesh *mesh);
bool mesh_hollow_cube(Mesh *mesh);
bool mesh_octahedron(Mesh *mesh);
bool mesh_floor(Mesh *mesh);
bool mesh_obj(Mesh *mesh,const char *path);
void scene_destroy(Scene *scene);
bool sample_scene(Scene *scene);
bool scene_add_obj(Scene *scene,const char *path);
#endif
