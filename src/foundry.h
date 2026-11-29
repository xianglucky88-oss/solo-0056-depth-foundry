#ifndef FOUNDRY_H
#define FOUNDRY_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct { float x,y,z; } Vec;
typedef struct { uint8_t r,g,b; } Color;
typedef struct { Vec v[3]; } Triangle;
typedef struct { float x,y, inv; } PixelVertex;

/* 拓扑边：以 OBJ 源位置索引（排序后的两个端点）作为身份，与坐标无关。 */
typedef struct {
    uint32_t a, b;            /* 排序后的源位置索引 */
    uint32_t faces[4];        /* 引用该边的面，最多记录四条 */
    uint32_t face_count;      /* 引用面数（可能大于四） */
    float dot;                /* 两面法向点积；仅两面时有意义 */
} EdgeInfo;

typedef struct {
    EdgeInfo *items;          /* 去重后的边 */
    size_t count, capacity;
    int32_t *slot;            /* 开放寻址哈希槽，空槽为 -1，存 items 的下标 */
    size_t slots;
    bool built;
} EdgeSet;

typedef struct { Triangle *faces; size_t count, capacity; uint32_t *index; EdgeSet edges; } Mesh;
typedef struct { Mesh mesh; Vec position; float angle, scale; Color color; const char *name; } Object;
typedef struct { Object objects[8]; size_t count; } Scene;
typedef struct { Vec eye, right, up, forward; float near, zoom; } Camera;
typedef struct { int width,height; uint8_t *rgb; float *depth; uint16_t *owner; } Frame;
typedef enum { BEAUTY, DEPTH, NORMAL } Mode;
typedef enum { EDGE_BOUNDARY, EDGE_CREASE, EDGE_NONMANIFOLD, EDGE_SMOOTH } EdgeClass;

/* 50,000 顶点上限之上留出的合成索引段，供未携带源索引的面使用。 */
#define SYNTHETIC_BASE 50000u
static inline uint32_t synthetic_key(size_t face,int corner) {
    return SYNTHETIC_BASE+(uint32_t)face*3u+(uint32_t)corner;
}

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
Color shade(Color base,Vec normal);
Color encode_normal(Vec normal);
Color encode_depth(float depth);
bool frame_init(Frame *frame,int width,int height);
void frame_clear(Frame *frame);
void frame_destroy(Frame *frame);
void write_pixel(Frame *frame,size_t index,float inv,Color color,uint16_t id);
uint16_t pick_owner(const Frame *frame,int x,int y);
void highlight(Frame *frame,uint16_t selected);
void render(Frame *frame,Scene *scene,Camera camera,Mode mode,uint16_t selected,bool inspect,float crease_degrees);
void frame_grayscale(Frame *frame);
bool write_ppm(const Frame *frame,const char *path);
bool mesh_push(Mesh *mesh, Triangle triangle);
bool mesh_index_push(Mesh *mesh,Triangle triangle,const uint32_t index[3]);
void mesh_destroy(Mesh *mesh);
bool mesh_cube(Mesh *mesh);
bool mesh_octahedron(Mesh *mesh);
bool mesh_floor(Mesh *mesh);
bool mesh_obj(Mesh *mesh,const char *path);
void mesh_ensure_edges(Mesh *mesh);
const EdgeInfo *edge_lookup(const EdgeSet *set,uint32_t a,uint32_t b);
EdgeClass edge_classify(const EdgeInfo *info,float crease_degrees);
size_t edge_count_class(const Mesh *mesh,EdgeClass class_id,float crease_degrees);
Color edge_color(EdgeClass class_id);
void render_edges(Frame *frame,const Object *object,Mesh *mesh,float crease_degrees,Camera camera);
void scene_destroy(Scene *scene);
bool sample_scene(Scene *scene);
bool scene_add_obj(Scene *scene,const char *path);
#endif
