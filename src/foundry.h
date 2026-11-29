#ifndef FOUNDRY_H
#define FOUNDRY_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct { float x,y,z; } Vec;
typedef struct { uint8_t r,g,b; } Color;
typedef struct { Vec v[3]; } Triangle;
typedef struct { float x,y, inv; } PixelVertex;
/*
 * 网格同时保存面（渲染/拾取直接使用）与索引化的顶点和拓扑。
 * 拓扑只按源网格的顶点索引建立：坐标重合但索引不同的顶点保持断开，
 * 因此未焊接的接缝不会被当作连通表面。
 */
typedef struct Mesh {
    Triangle *faces;
    size_t count, capacity;
    Vec *verts;
    size_t vcount, vcap;
    size_t *index;          /* 3*count，每个角的顶点索引 */
    int *opposite;          /* 3*count，共享对边的角；边界为 -1 */
    size_t *edge_verts;     /* 2*edge_count，唯一边的顶点对 */
    size_t edge_count;
    size_t *component;      /* 每个顶点所属连通片 */
    size_t components;
} Mesh;
typedef struct { Mesh mesh; Vec position; float angle, scale; Color color; const char *name; } Object;
typedef struct { Object objects[8]; size_t count; } Scene;
typedef struct { Vec eye, right, up, forward; float near, zoom; } Camera;
typedef struct { int width,height; uint8_t *rgb; float *depth; uint16_t *owner; } Frame;
typedef enum { BEAUTY, DEPTH, NORMAL } Mode;

typedef struct {
    bool hit;
    uint16_t owner;
    size_t face;
    Vec point;              /* 世界空间落点 */
} PickHit;

typedef struct {
    bool set;
    uint16_t owner;
    size_t face;
    Vec world;              /* 世界空间落点，用于标记与持久显示 */
    Vec local;              /* 物体局部空间落点，用于测地计算 */
} MeasurePoint;

typedef struct {
    MeasurePoint points[2];
    Vec *path;              /* 世界空间贴地路径折线 */
    size_t path_count;
    bool reachable;         /* 两点都取定时是否存在表面路径 */
    float length;           /* 场景单位下的路径长度 */
} Measurement;

Vec add(Vec a, Vec b);
Vec subtract(Vec a,Vec b);
Vec scale(Vec v,float value);
float dot(Vec a,Vec b);
Vec cross(Vec a,Vec b);
Vec unit(Vec v);
float length3(Vec v);
Vec rotate_y(Vec v,float angle);
Vec camera_space(Camera camera,Vec world);
Camera orbit(float yaw,float pitch,float radius,float zoom);
Triangle object_face(const Object *object,Triangle local);
Vec object_to_world(const Object *object,Vec local);
Vec world_to_local(const Object *object,Vec world);
Vec face_normal(Triangle triangle);
size_t clip_near(Triangle input,float near,Vec output[4]);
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
void overlay_pixel(Frame *frame,int x,int y,float inv,Color color);
void overlay_line(Frame *frame,Camera camera,Vec a,Vec b,Color color);
void overlay_marker(Frame *frame,Camera camera,Vec center,Color color);
uint16_t pick_owner(const Frame *frame,int x,int y);
PickHit ray_pick(const Scene *scene,const Frame *frame,Camera camera,int px,int py);
void highlight(Frame *frame,uint16_t selected);
void render(Frame *frame,const Scene *scene,Camera camera,Mode mode,uint16_t selected);
void render_measured(Frame *frame,const Scene *scene,Camera camera,Mode mode,uint16_t selected,
                     const Measurement *measure);
void frame_grayscale(Frame *frame);
bool write_ppm(const Frame *frame,const char *path);
bool mesh_push(Mesh *mesh, Triangle triangle);
bool mesh_indexed(Mesh *mesh,const Vec *verts,size_t vcount,const size_t *index,size_t faces);
bool mesh_compile(Mesh *mesh);
void mesh_destroy(Mesh *mesh);
bool mesh_cube(Mesh *mesh);
bool mesh_octahedron(Mesh *mesh);
bool mesh_floor(Mesh *mesh);
bool mesh_obj(Mesh *mesh,const char *path);
void scene_destroy(Scene *scene);
bool sample_scene(Scene *scene);
bool scene_add_obj(Scene *scene,const char *path);

void measure_reset(Measurement *measure);
/* 两点都已取定时计算贴地最短路径；不同物体或不同连通片返回 reachable=false。 */
bool measure_compute(Measurement *measure,const Scene *scene);
#endif
