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
typedef struct { int width,height; uint8_t *rgb; float *depth; uint16_t *owner; } Frame;
typedef enum { BEAUTY, DEPTH, NORMAL } Mode;

/* Depth reference plate ("negative"): a self-contained capture of one view. */
#define PLATE_LIMIT 4096
typedef struct {
    int width,height;
    Camera camera;          /* orbit parameters and framing used at capture */
    float yaw,pitch,radius,zoom;
    uint8_t *rgba;          /* width*height*4, alpha 0 for empty background pixels */
    float *inv;             /* inverse view-space depth, 0 where the pixel is empty */
} Plate;

bool plate_capture(Plate *plate,const Frame *frame,float yaw,float pitch,float radius);
bool plate_write(const Plate *plate,const char *path);
bool plate_read(Plate *plate,const char *path);
void plate_destroy(Plate *plate);
#define PLATE_OWNER_CLEAR 0u     /* composite: covered pixels cannot be picked */
#define PLATE_OWNER_SOLO 0xffffu /* solo: covered pixels are opaque */
void plate_composite(Frame *frame,const Plate *plate,Camera camera,uint16_t plate_owner);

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
typedef void (*PixelWriter)(Frame *frame,size_t index,float inv,Color color,uint16_t id);
PixelVertex project(const Frame *frame,Camera camera,Vec point);
float edge(PixelVertex a,PixelVertex b,float x,float y);
void rasterize_with(Frame *frame,const PixelVertex v[3],Color color,uint16_t id,PixelWriter write);
void rasterize(Frame *frame,const PixelVertex v[3],Color color,uint16_t id);
void rasterize_flat(Frame *frame,const PixelVertex v[3],float inv,Color color,uint16_t id,PixelWriter write);
Color shade(Color base,Vec normal);
Color encode_normal(Vec normal);
Color encode_depth(float depth);
bool frame_init(Frame *frame,int width,int height);
void frame_clear(Frame *frame);
void frame_destroy(Frame *frame);
void write_pixel(Frame *frame,size_t index,float inv,Color color,uint16_t id);
void write_pixel_plate(Frame *frame,size_t index,float inv,Color color,uint16_t id);
uint16_t pick_owner(const Frame *frame,int x,int y);
void highlight(Frame *frame,uint16_t selected);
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
