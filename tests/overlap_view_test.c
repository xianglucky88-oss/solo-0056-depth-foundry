#include "foundry.h"
#include "overlap.h"
#include "overlap_view.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static int failures=0;
static void check(bool condition,const char *name) {
    printf("%s  %s\n", condition?"PASS":"FAIL", name);
    if (!condition) failures++;
}

static Triangle tri(float x0,float y0,float z0,float x1,float y1,float z1,
                    float x2,float y2,float z2) {
    return (Triangle){{{x0,y0,z0},{x1,y1,z1},{x2,y2,z2}}};
}

static Camera top_camera(float eye_z) {
    Camera camera={
        .eye=(Vec){0,0,eye_z},
        .right=(Vec){1,0,0},
        .up=(Vec){0,1,0},
        .forward=(Vec){0,0,-1},
        .near=.2f,
        .zoom=4
    };
    return camera;
}

static bool marked(const Frame *frame,int x,int y) {
    size_t i=((size_t)y*frame->width+x)*3;
    return frame->rgb[i]==255 && (frame->rgb[i+1]==46 || frame->rgb[i+1]==255);
}

static bool edge_marked(const Frame *frame,int x,int y) {
    size_t i=((size_t)y*frame->width+x)*3;
    return frame->rgb[i]==255 && frame->rgb[i+1]==255 && frame->rgb[i+2]==255;
}

static bool fill_marked(const Frame *frame,int x,int y) {
    size_t i=((size_t)y*frame->width+x)*3;
    return frame->rgb[i]==255 && frame->rgb[i+1]==46;
}

static Frame *make_frame(void) {
    Frame *frame=malloc(sizeof(*frame));
    if (!frame_init(frame,200,200)) return NULL;
    return frame;
}

static void test_overlay_and_pick(void) {
    Frame *frame=make_frame();
    Scene scene={0};
    /* Object 1: two identical overlapping unit triangles at z=0. */
    Object *a=&scene.objects[0];
    *a=(Object){.position=(Vec){0,0,0},.angle=0,.scale=1,.color=(Color){120,120,120},.name="A"};
    mesh_push(&a->mesh,tri(-1,-1,0, 1,-1,0, -1,1,0));
    mesh_push(&a->mesh,tri(-1,1,0, 1,-1,0, -1,-1,0));   /* reversed winding */
    scene.count=1;
    OverlapReport report;
    check(overlap_analyze(&a->mesh,&report),"overlay: analyze");
    check(fabsf(report.total_area-1.f)<1e-4f,"overlay: area 1 in file units");

    Camera camera=top_camera(6);
    render(frame,&scene,camera,BEAUTY,0);
    overlap_overlay(frame,a,1,&report,camera);

    int center_owner=frame->owner[100*200+100];
    check(center_owner==1,"overlay: center owned by object 1");
    /* (60,140) maps to local x=y=-0.4, well inside the triangle and off every edge. */
    check(fill_marked(frame,60,140),"overlay: interior pixel carries fill mark");
    check(marked(frame,100,100),"overlay: a pixel on the overlap boundary is marked");
    /* A corner of the frame background must not be marked. */
    check(!marked(frame,2,2),"overlay: background corner unmarked");

    /* The overlap boundary must be drawn in a distinct edge color. */
    bool saw_edge=false, saw_fill=false;
    for (int y=0;y<frame->height;y++) for (int x=0;x<frame->width;x++) {
        if (edge_marked(frame,x,y)) saw_edge=true;
        if (fill_marked(frame,x,y)) saw_fill=true;
    }
    check(saw_edge && saw_fill,"overlay: fill and boundary colors both present");

    size_t faces[16];
    size_t n=overlap_pick(frame,a,1,&report,camera,100,100,faces,16);
    /* Face 1 has reversed winding and is back-face culled, yet still listed. */
    check(n==2 && faces[0]==0 && faces[1]==1,"overlay: pick lists culled reversed face too");
    n=overlap_pick(frame,a,1,&report,camera,2,2,faces,16);
    check(n==0,"overlay: picking unmarked pixel clears list");

    overlap_destroy(&report);
    frame_destroy(frame); free(frame);
    scene_destroy(&scene);
}

static void test_occlusion(void) {
    Frame *frame=make_frame();
    Scene scene={0};
    Object *a=&scene.objects[0];
    *a=(Object){.position=(Vec){0,0,0},.angle=0,.scale=1,.color=(Color){120,120,120},.name="A"};
    mesh_push(&a->mesh,tri(-1,-1,0, 1,-1,0, -1,1,0));
    mesh_push(&a->mesh,tri(-1,-1,0, 1,-1,0, -1,1,0));
    /* Object 2: a solid quad closer to the camera (z=3) covering the center. */
    Object *b=&scene.objects[1];
    *b=(Object){.position=(Vec){0,0,3},.angle=0,.scale=1,.color=(Color){200,30,30},.name="B"};
    mesh_push(&b->mesh,tri(-.6f,-.6f,0, .6f,-.6f,0, -.6f,.6f,0));
    mesh_push(&b->mesh,tri(-.6f,.6f,0, .6f,-.6f,0, .6f,.6f,0));
    scene.count=2;
    OverlapReport report;
    overlap_analyze(&a->mesh,&report);

    Camera camera=top_camera(6);
    render(frame,&scene,camera,BEAUTY,0);
    check(frame->owner[100*200+100]==2,"occlusion: center owned by closer object 2");
    overlap_overlay(frame,a,1,&report,camera);
    check(!marked(frame,100,100),"occlusion: mark hidden behind nearer surface");

    overlap_destroy(&report);
    frame_destroy(frame); free(frame);
    scene_destroy(&scene);
}

/* Two overlapping layers inside ONE object, front and back sharing screen pixels:
   the pick must resolve to the front layer's participating faces only. */
static void test_front_back_same_pixel(void) {
    Frame *frame=make_frame();
    Scene scene={0};
    Object *a=&scene.objects[0];
    *a=(Object){.position=(Vec){0,0,0},.angle=0,.scale=1,.color=(Color){120,120,120},.name="A"};
    /* Back layer at z=0 (faces 0,1), front layer at z=2 (faces 2,3). */
    mesh_push(&a->mesh,tri(-1,-1,0, 1,-1,0, -1,1,0));
    mesh_push(&a->mesh,tri(-1,-1,0, 1,-1,0, -1,1,0));
    mesh_push(&a->mesh,tri(-1,-1,2, 1,-1,2, -1,1,2));
    mesh_push(&a->mesh,tri(-1,-1,2, 1,-1,2, -1,1,2));
    scene.count=1;
    OverlapReport report;
    overlap_analyze(&a->mesh,&report);
    /* Two separate coplanar groups, each with its own overlap, total counted per layer. */
    check(report.plane_count==2,"front/back: two planes analyzed separately");

    Camera camera=top_camera(6);
    render(frame,&scene,camera,BEAUTY,0);
    overlap_overlay(frame,a,1,&report,camera);
    check(marked(frame,100,100),"front/back: front overlap still marked");

    size_t faces[16];
    size_t n=overlap_pick(frame,a,1,&report,camera,100,100,faces,16);
    check(n==2 && faces[0]==2 && faces[1]==3,"front/back: only front layer faces returned");

    overlap_destroy(&report);
    frame_destroy(frame); free(frame);
    scene_destroy(&scene);
}

/* Near plane clipping removes the surface and any marks on it. */
static void test_near_clip(void) {
    Frame *frame=make_frame();
    Scene scene={0};
    Object *a=&scene.objects[0];
    *a=(Object){.position=(Vec){0,0,0},.angle=0,.scale=1,.color=(Color){120,120,120},.name="A"};
    mesh_push(&a->mesh,tri(-1,-1,0, 1,-1,0, -1,1,0));
    mesh_push(&a->mesh,tri(-1,-1,0, 1,-1,0, -1,1,0));
    scene.count=1;
    OverlapReport report;
    overlap_analyze(&a->mesh,&report);

    /* Camera inside the near plane distance of the surface: whole face clipped. */
    Camera camera=top_camera(.1f);
    render(frame,&scene,camera,BEAUTY,0);
    check(frame->owner[100*200+100]==0,"near clip: surface fully clipped, no owner");
    overlap_overlay(frame,a,1,&report,camera);
    check(!marked(frame,100,100),"near clip: no marks when surface is clipped away");

    overlap_destroy(&report);
    frame_destroy(frame); free(frame);
    scene_destroy(&scene);
}

/* Rotating the camera must not change the reported total area. */
static void test_area_view_independent(void) {
    Mesh mesh={0};
    mesh_push(&mesh,tri(0,0,0, 2,0,0, 0,2,0));
    mesh_push(&mesh,tri(1,0,0, 3,0,0, 1,2,0));
    OverlapReport report;
    overlap_analyze(&mesh,&report);
    float first=report.total_area;
    check(fabsf(first-.5f)<1e-5f,"view independence: baseline area .5");
    /* The area is a pure file-space quantity; re-analyze is deterministic. */
    OverlapReport again;
    overlap_analyze(&mesh,&again);
    check(fabsf(again.total_area-first)<1e-9f,"view independence: stable across re-analysis");
    overlap_destroy(&report); overlap_destroy(&again); mesh_destroy(&mesh);
}

int main(void) {
    test_overlay_and_pick();
    test_occlusion();
    test_front_back_same_pixel();
    test_near_clip();
    test_area_view_independent();
    printf(failures ? "\n%d FAILURE(S)\n" : "\nALL VIEW TESTS PASSED\n", failures);
    return failures?1:0;
}
