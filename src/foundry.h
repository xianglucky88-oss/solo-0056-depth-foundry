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

/*
 * A Frame is a window onto a virtual canvas of width x height pixels.  Only
 * the tile [origin_x, origin_x+tile_width) x [origin_y, origin_y+tile_height)
 * is stored, but every pixel keeps its canvas coordinate, so projecting,
 * clipping, clearing, sorting and outlining all behave as if the whole frame
 * were present regardless of which tile is being produced.
 */
typedef struct {
    int width, height;          /* virtual canvas size in pixels */
    int origin_x, origin_y;     /* canvas coordinate of the tile's top-left pixel */
    int tile_width, tile_height;/* stored tile size */
    uint8_t *rgb; float *depth; uint16_t *owner;
} Frame;
typedef enum { BEAUTY, DEPTH, NORMAL } Mode;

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
bool frame_init_tile(Frame *frame,int width,int height,int origin_x,int origin_y,int tile_width,int tile_height);
void frame_clear(Frame *frame);
void frame_destroy(Frame *frame);
void write_pixel(Frame *frame,size_t index,float inv,Color color,uint16_t id);
uint16_t pick_owner(const Frame *frame,int x,int y);
void highlight(Frame *frame,uint16_t selected);
void render(Frame *frame,const Scene *scene,Camera camera,Mode mode,uint16_t selected);
void frame_grayscale(Frame *frame);
bool sample_scene(Scene *scene);
bool scene_add_obj(Scene *scene,const char *path);
void scene_destroy(Scene *scene);
bool mesh_push(Mesh *mesh, Triangle triangle);
void mesh_destroy(Mesh *mesh);
bool mesh_cube(Mesh *mesh);
bool mesh_octahedron(Mesh *mesh);
bool mesh_floor(Mesh *mesh);
bool mesh_obj(Mesh *mesh,const char *path);

typedef struct { int x,y,width,height; } PixelRect;

/*
 * Streaming PNG export.  The writer accepts one row at a time and compresses
 * straight to the file through a fixed-size output buffer, so a 12000 x 8000
 * export never needs a full-size pixel or encoded buffer in memory.
 */
typedef struct PngWriter PngWriter;
PngWriter *png_writer_open(const char *path,int width,int height);
bool png_writer_row(PngWriter *writer,const uint8_t *rgb);
bool png_writer_finish(PngWriter *writer);
void png_writer_abort(PngWriter *writer);
/* Encoder memory (filtered scanline plus fixed output buffer) for a given width. */
size_t png_writer_footprint(int width);

/*
 * Renders the requested region of a width x height canvas -- with the same
 * camera, mode and selection as the window -- and streams it to a PNG.  The
 * region must lie inside the canvas.  Because the canvas is rendered in
 * horizontal bands whose pixels carry canvas coordinates, every exported pixel
 * is identical to the corresponding pixel of the full-size render.  peak_bytes,
 * when non-NULL, receives the largest combined pixel + encoder footprint.
 */
bool render_png(const Scene *scene,Camera camera,Mode mode,uint16_t selected,
                int width,int height,PixelRect region,const char *path,size_t *peak_bytes);
#endif
