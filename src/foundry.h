#ifndef FOUNDRY_H
#define FOUNDRY_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* ---- rendering-side float geometry ---- */
typedef struct { float x,y,z; } Vec;
typedef struct { uint8_t r,g,b; } Color;
typedef struct { Vec v[3]; } Triangle;
typedef struct { float x,y, inv; } PixelVertex;
typedef struct { Triangle *faces; size_t count, capacity; } Mesh;
typedef struct { Vec eye, right, up, forward; float near, zoom; } Camera;
typedef struct { int width,height; uint8_t *rgb; float *depth; uint16_t *owner; } Frame;
typedef enum { BEAUTY, DEPTH, NORMAL } Mode;

/* ---- editing-side double geometry ---- */
typedef struct { double x,y,z; } DVec;
typedef struct { double m[3][3]; } Mat3;
typedef struct { Mat3 a; DVec t; } XForm;

#define MAX_NODES 16
#define MAX_IMPORT 8
#define MAX_HIT 8
#define MAX_HULL 256

/* Convex hull of a mesh in its own local frame, used for exact solid-solid
   collision: SAT over hulls keeps edge and vertex contacts and never reports
   two separated surfaces as touching just because they are coplanar. */
typedef struct {
    DVec points[MAX_HULL];
    size_t count;
    DVec edges[MAX_HULL*3];
    size_t edge_count;
    DVec face_normals[MAX_HULL];
    size_t normal_count;
} Hull;

typedef struct {
    bool active;
    Mesh mesh;
    Hull hull;
    Color color;
    const char *name;
    int parent;                 /* -1 for a root node */
    int children[MAX_NODES];
    size_t child_count;
    XForm local;                /* relative to parent */
    XForm world;                /* cached, includes every ancestor */
} Node;

typedef struct { Node nodes[MAX_NODES]; size_t count; size_t imports; } Scene;

typedef struct { DVec origin, dir; } Ray;
typedef struct { bool contact, already, traveled_full; double distance; size_t hit[MAX_HIT]; size_t hit_count; } TrialResult;

/* float vector math (rendering) */
Vec add(Vec a,Vec b);
Vec subtract(Vec a,Vec b);
Vec scale(Vec v,float value);
float dot(Vec a,Vec b);
Vec cross(Vec a,Vec b);
Vec unit(Vec v);

/* double vector math (editing/collision) */
DVec dvec(double x,double y,double z);
DVec dadd(DVec a,DVec b);
DVec dsub(DVec a,DVec b);
DVec dmul(DVec a,double s);
double ddot(DVec a,DVec b);
DVec dcross(DVec a,DVec b);
double dlen(DVec a);
DVec dunit(DVec a);
Vec fvec(DVec v);
DVec dvec_of(Vec v);

/* matrices and transforms */
Mat3 mat_identity(void);
Mat3 mat_rotation(DVec axis,double angle);
Mat3 mat_mul(Mat3 a,Mat3 b);
DVec mat_apply(Mat3 a,DVec v);
double mat_determinant(Mat3 a);
Mat3 mat_inverse(Mat3 a);
XForm xform_identity(void);
DVec xform_point(XForm x,DVec p);
DVec xform_vector(XForm x,DVec v);
XForm xform_mul(XForm a,XForm b);
XForm xform_inverse(XForm x);
XForm xform_trs(DVec origin,Mat3 rotation,DVec scale);
DVec xform_axis(XForm x,DVec local_axis);

/* scene graph */
void scene_init(Scene *scene);
void scene_destroy(Scene *scene);
void scene_update(Scene *scene);
size_t scene_add_node(Scene *scene,const char *name,Color color);
bool node_is_ancestor(const Scene *scene,size_t ancestor,size_t node);
bool scene_reparent(Scene *scene,size_t node,int new_parent);
bool scene_detach(Scene *scene,size_t node);

/* local-axis editing, applied to the node and its whole subtree */
DVec node_axis(const Scene *scene,size_t node,int axis);
bool edit_translate(Scene *scene,size_t node,int axis,double delta);
bool edit_rotate(Scene *scene,size_t node,int axis,double angle);
bool edit_scale_axis(Scene *scene,size_t node,int axis,double multiplier);

/* world-space triangle access */
Triangle node_world_face(const Scene *scene,size_t node,size_t face);
void node_world_face_d(const Scene *scene,size_t node,size_t face,DVec out[3]);

/* continuous collision: convex-hull SAT between solid parts */
bool triangle_nonzero(DVec a[3]);
Hull mesh_hull(const Mesh *mesh);
double swept_hull(const DVec moving[],size_t mc,const DVec edge_m[],size_t mec,
                  const DVec face_m[],size_t fnc_m,
                  const DVec stationary[],size_t sc,const DVec edge_s[],size_t sec,
                  const DVec face_s[],size_t fnc_s,
                  DVec velocity,double limit,bool *touching,bool *reaches);

/* trial assembly along a current node axis */
TrialResult scene_trial(Scene *scene,size_t node,int axis,double distance);
bool trial_apply(Scene *scene,const TrialResult *result,size_t node,int axis,double distance);

/* picking */
bool ray_triangle(Ray ray,const DVec tri[3],double *distance);
size_t pick_ray(const Scene *scene,Ray ray);
Ray camera_ray(const Camera *camera,const Frame *frame,int x,int y);
uint16_t pick_owner(const Frame *frame,int x,int y);

/* rendering */
Vec camera_space(Camera camera,Vec world);
Camera orbit(double yaw,double pitch,double radius,double zoom);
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
void highlight(Frame *frame,uint16_t selected);
void render(Frame *frame,const Scene *scene,Camera camera,Mode mode,uint16_t selected);
void frame_grayscale(Frame *frame);
bool write_ppm(const Frame *frame,const char *path);

/* meshes */
bool mesh_push(Mesh *mesh,Triangle triangle);
void mesh_destroy(Mesh *mesh);
bool mesh_cube(Mesh *mesh);
bool mesh_octahedron(Mesh *mesh);
bool mesh_floor(Mesh *mesh);
bool mesh_box(Mesh *mesh,double sx,double sy,double sz);
bool mesh_plate(Mesh *mesh,double width,double height,double thickness);
bool mesh_obj(Mesh *mesh,const char *path);

/* scene content */
bool sample_scene(Scene *scene);
bool scene_add_obj(Scene *scene,const char *path);
#endif
