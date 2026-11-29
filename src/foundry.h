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
typedef struct { Vec eye, right, up, forward; float near, zoom; bool ortho; float fit_radius; } Camera;
typedef struct { int width,height; uint8_t *rgb; float *depth; uint16_t *owner; } Frame;
typedef enum { BEAUTY, DEPTH, NORMAL } Mode;

/* 刚体变换：world = rotate*local + translate（行主序，m[row][col]） */
typedef struct { float m[3][3]; Vec t; } Rigid;
typedef struct { Vec base; Vec revised; bool have_base, have_revised; } AnchorPair;
typedef struct { bool hit; Vec point; float along; } RayHit;

typedef enum {
    ALIGN_OK = 0,
    ALIGN_TOO_FEW,
    ALIGN_BASE_COLLINEAR,
    ALIGN_REVISED_COLLINEAR,
    ALIGN_NOT_UNIQUE,
    ALIGN_OVER_TOLERANCE
} AlignStatus;

typedef struct {
    AlignStatus status;
    Rigid rigid;
    size_t over_pair;
    float over_distance;
    float max_distance;
} AlignResult;

#define COMPARE_PAIR_LIMIT 32
typedef struct {
    Mesh base_mesh;
    Mesh revised_mesh;
    char *base_path;
    char *revised_path;
    Rigid rigid;
    bool aligned;
    AnchorPair pairs[COMPARE_PAIR_LIMIT];
    size_t pair_count;
    float locate_tolerance;
    float depth_tolerance;
    float fit_span;
    /* 校准取景：两版各自的环绕角与缩放（半径固定，由包围球决定） */
    float base_yaw, base_pitch, base_zoom;
    float revised_yaw, revised_pitch, revised_zoom;
    Vec base_target, revised_target;
    float orbit_radius;
    /* 校样取景：两版共享 */
    float proof_yaw, proof_pitch, proof_zoom;
    Vec proof_target;
    int width, height;
    AlignStatus last_status;
    float last_max_distance;
    size_t last_over_pair;
} Compare;

typedef struct {
    int width, height;
    uint8_t *rgb;
    float *base_z;
    float *revised_z;
    uint8_t *class_id;
} Proof;

typedef enum {
    PROOF_BACKGROUND = 0,
    PROOF_BASE_ONLY,
    PROOF_REVISED_ONLY,
    PROOF_NEAR,
    PROOF_FAR,
    PROOF_MATCH
} ProofClass;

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
Color encode_depth(float inv);
bool frame_init(Frame *frame,int width,int height);
void frame_clear(Frame *frame);
void frame_destroy(Frame *frame);
void write_pixel(Frame *frame,size_t index,float inv,Color color,uint16_t id);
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

/* 网格包围信息 */
Vec mesh_center(const Mesh *mesh);
float mesh_span(const Mesh *mesh,Vec center);

/* 正交取景与射线拾取 */
Camera ortho_camera(Vec target,float yaw,float pitch,float radius,float zoom);
RayHit ortho_pick(const Mesh *mesh,const Rigid *rigid,Camera camera,float ndc_x,float ndc_y,float aspect);

/* 刚体配准 */
Rigid rigid_identity(void);
Vec rigid_apply(const Rigid *rigid,Vec p);
Rigid rigid_inverse(const Rigid *rigid);
bool points_collinear(const Vec *points,size_t count,float span);
AlignResult rigid_align(const AnchorPair *pairs,size_t count,float tolerance);
const char *align_message(AlignStatus status);

/* 双版校准与正交校样 */
Compare *compare_open(const char *base_path,const char *revised_path);
void compare_close(Compare *compare);
Camera compare_calib_camera(const Compare *compare,int side);
RayHit compare_pick(const Compare *compare,int side,int x,int y,int viewport_width,int viewport_height);
AlignStatus compare_confirm(Compare *compare);
bool compare_pop_pair(Compare *compare);
size_t compare_complete_pairs(const Compare *compare);
void compare_render_calib(const Compare *compare,Frame *base_frame,Frame *revised_frame);
bool proof_init(Proof *proof,int width,int height);
void proof_destroy(Proof *proof);
void proof_render(Proof *proof,const Compare *compare,Camera camera);
ProofClass proof_classify(const Proof *proof,int x,int y,float *base_depth,float *revised_depth,float *delta);
#endif
