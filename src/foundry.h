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

#define OBJECT_MATERIAL_LIMIT 16
#define MATERIAL_NAME_LIMIT 32
#define FACE_SIDE_BACK 1u

/* One entry per source triangle: the material name index assigned by the OBJ. */
typedef struct { uint8_t material; } FaceMeta;
typedef struct {
    FaceMeta *faces;
    size_t count, capacity;
    char names[OBJECT_MATERIAL_LIMIT][MATERIAL_NAME_LIMIT];
    size_t name_count;
} Materials;

typedef struct {
    bool front;       /* front winding side carries a coat */
    bool back;        /* back winding side carries a coat */
    Color front_color;
    Color back_color;
} FacePaint;
typedef struct {
    FacePaint *faces;
    size_t count, capacity;
} Paint;

typedef struct {
    Mesh mesh;
    Materials materials;
    Paint paint;
    Vec position;
    float angle, scale;
    Color color;
    const char *name;
} Object;
typedef struct { Object objects[8]; size_t count; } Scene;
typedef struct { Vec eye, right, up, forward; float near, zoom; } Camera;
typedef struct {
    int width,height;
    uint8_t *rgb;
    float *depth;
    uint16_t *owner;   /* object id: 0 background, i+1 for scene object i */
    uint32_t *slot;    /* packed source face index + side bit for the visible surface */
} Frame;
typedef enum { BEAUTY, DEPTH, NORMAL, PAINT } Mode;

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
void rasterize(Frame *frame,const PixelVertex v[3],Color color,uint16_t id,uint32_t slot);
Color shade(Color base,Vec normal);
Color encode_normal(Vec normal);
Color encode_depth(float depth);
bool frame_init(Frame *frame,int width,int height);
void frame_clear(Frame *frame);
void frame_destroy(Frame *frame);
void write_pixel(Frame *frame,size_t index,float inv,Color color,uint16_t id,uint32_t slot);
uint16_t pick_owner(const Frame *frame,int x,int y);
uint32_t frame_slot(const Frame *frame,size_t index);
uint32_t pack_slot(size_t face,unsigned side);
size_t slot_face(uint32_t slot);
unsigned slot_side(uint32_t slot);
void highlight(Frame *frame,uint16_t selected);
void render(Frame *frame,const Scene *scene,Camera camera,Mode mode,uint16_t selected);
/* Paint-mode render: the selected object's selected material is drawn two-sided. */
void render_paint(Frame *frame,const Scene *scene,Camera camera,uint16_t selected,size_t material);
/* Apply a brush segment in screen pixels against a frame rendered with render_paint. */
void paint_stroke(Frame *frame,Scene *scene,uint16_t selected,size_t material,Color color,int x0,int y0,int x1,int y1);
void frame_grayscale(Frame *frame);
bool write_ppm(const Frame *frame,const char *path);
bool mesh_push(Mesh *mesh, Triangle triangle);
void mesh_destroy(Mesh *mesh);
bool materials_push(Materials *materials,uint8_t material);
void materials_destroy(Materials *materials);
size_t materials_lookup_or_add(Materials *materials,const char *name);
bool paint_ensure(Paint *paint,size_t face_count);
void paint_destroy(Paint *paint);
bool mesh_cube(Mesh *mesh);
bool mesh_octahedron(Mesh *mesh);
bool mesh_floor(Mesh *mesh);
bool mesh_obj(Mesh *mesh,Materials *materials,const char *path);
void scene_destroy(Scene *scene);
bool sample_scene(Scene *scene);
bool scene_add_obj(Scene *scene,const char *path);
#endif
