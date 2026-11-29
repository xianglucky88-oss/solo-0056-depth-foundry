/* Core turntable checks, runnable on a plain C toolchain.
   Build: gcc -std=c17 -O2 -Wall -Wextra -Werror -Isrc with all src C files,
   this test file, and -lm.
   The analytic radius must satisfy margins and the near plane at every yaw,
   including the angles lying between two output frames. */
#include "foundry.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

static int failures;

static void check(int condition,const char *message) {
    printf("  %s %s\n",condition?"ok":"FAIL",message);
    if (!condition) failures++;
}

static Object make_object(Mesh mesh,Vec position,float angle,float scale) {
    return (Object){.mesh=mesh,.position=position,.angle=angle,.scale=scale,.color={100,150,200},.name="part"};
}

static bool frame_contains(const Frame *frame) {
    for (size_t i=0;i<(size_t)frame->width*frame->height;i++)
        if (frame->owner[i]) return true;
    return false;
}

/* Sample the full yaw circle far more densely than any output frame spacing. */
#define DENSE_SAMPLES 200000

static void breach_scan(const Object *object,int width,int height,float zoom,
                        float near_plane,float pitch,float radius,
                        int *near_breaches,int *margin_breaches,
                        float *slack_x,float *slack_y,float *slack_z) {
    Vec low,high,center;
    object_bounds(object,&low,&high);
    center=scale(add(low,high),.5f);
    float max_x=width*.5f*(1-.1f), max_y=height*.5f*(1-.1f);
    *near_breaches=0; *margin_breaches=0;
    *slack_x=*slack_y=*slack_z=1e30f;
    for (int s=0;s<DENSE_SAMPLES;s++) {
        float yaw=(float)(2*M_PI*s/DENSE_SAMPLES);
        Camera camera=turntable_camera(center,yaw,pitch,radius,zoom);
        for (size_t f=0;f<object->mesh.count;f++)
            for (int j=0;j<3;j++) {
                Vec view=camera_space(camera,object_point(object,object->mesh.faces[f].v[j]));
                float px=view.x*height*.5f*zoom/view.z;
                float py=view.y*height*.5f*zoom/view.z;
                if (view.z < near_plane-1e-5f) (*near_breaches)++;
                if (fabsf(px)>max_x+1e-4f || fabsf(py)>max_y+1e-4f) (*margin_breaches)++;
                *slack_z=fminf(*slack_z,view.z-near_plane);
                *slack_x=fminf(*slack_x,max_x-fabsf(px));
                *slack_y=fminf(*slack_y,max_y-fabsf(py));
            }
    }
}

/* Largest radius required anywhere on the circle, measured independently by
   dense angular sampling of the per-angle maximum (no analytic formulas). */
static float dense_minimum(const Object *object,int width,int height,float zoom,
                           float near_plane,float pitch) {
    Vec low,high,center;
    object_bounds(object,&low,&high);
    center=scale(add(low,high),.5f);
    float kx=(float)height*zoom/(.8f*width), ky=zoom/.8f, found=near_plane;
    for (int s=0;s<DENSE_SAMPLES;s++) {
        float yaw=(float)(2*M_PI*s/DENSE_SAMPLES);
        Camera camera=turntable_camera(center,yaw,pitch,0.f,zoom);
        for (size_t f=0;f<object->mesh.count;f++)
            for (int j=0;j<3;j++) {
                Vec v=camera_space(camera,object_point(object,object->mesh.faces[f].v[j]));
                float need_near=near_plane-v.z;
                float need_x=-v.z+kx*fabsf(v.x);
                float need_y=-v.z+ky*fabsf(v.y);
                found=fmaxf(found,fmaxf(need_near,fmaxf(need_x,need_y)));
            }
    }
    return found;
}

static void verify_constraints(const Object *object,int width,int height,float zoom,float near_plane,float pitch,const char *label) {
    float minimal=turntable_min_radius(object,width,height,zoom,near_plane,pitch);
    float radius=minimal*1.05f;
    check(isfinite(minimal) && minimal>=near_plane,"radius is finite and clears the near plane");

    int near_breaches,margin_breaches;
    float slack_x,slack_y,slack_z;
    breach_scan(object,width,height,zoom,near_plane,pitch,radius,
                &near_breaches,&margin_breaches,&slack_x,&slack_y,&slack_z);
    printf("  [%s %dx%d pitch=%.2f] R*=%.4f R=%.4f slack x=%.3f y=%.3f z=%.3f\n",
           label,width,height,pitch,minimal,radius,slack_x,slack_y,slack_z);
    check(near_breaches==0,"all vertices at or beyond the near plane continuously");
    check(margin_breaches==0,"all vertices keep one-tenth margins continuously");
    check(slack_x>0 && slack_y>0 && slack_z>0,"positive slack proves the framing holds");

    /* Tightness: the closed form must agree with an independent dense search,
       so it never pushes a slender part farther than the shortest valid radius. */
    float measured=dense_minimum(object,width,height,zoom,near_plane,pitch);
    float rel=fabsf(measured-minimal)/minimal;
    printf("  [%s] analytic R*=%.5f dense R*=%.5f relative gap=%.5f\n",label,minimal,measured,rel);
    check(rel<.002f,"minimum radius is tight against dense angular search");
}

int main(void) {
    Mesh cube={0}, octa={0}, rod={0};
    if (!mesh_cube(&cube) || !mesh_octahedron(&octa) || !mesh_cube(&rod)) return 2;
    /* A slender part: stretch the unit cube into a long thin rod. */
    for (size_t i=0;i<rod.count;i++)
        for (int j=0;j<3;j++) rod.faces[i].v[j]=(Vec){rod.faces[i].v[j].x*.06f,rod.faces[i].v[j].y,.06f*rod.faces[i].v[j].z};

    Object shapes[3]={
        make_object(cube,(Vec){-1,.85f,0},.3f,.85f),
        make_object(octa,(Vec){1,.9f,-.2f},.5f,.69f),
        make_object(rod,(Vec){0,1.2f,.8f},1.1f,1.6f)
    };
    struct {int width,height;} sizes[]={{760,480},{480,760},{400,400},{120,900},{900,120}};
    float pitches[]={0.f,.33f,-.9f,1.2f};
    for (int o=0;o<3;o++)
        for (unsigned z=0;z<sizeof(sizes)/sizeof(*sizes);z++)
            for (unsigned k=0;k<sizeof(pitches)/sizeof(*pitches);k++)
                verify_constraints(&shapes[o],sizes[z].width,sizes[z].height,1.6f,.2f,pitches[k],o==2?"rod":(o==1?"octa":"cube"));

    /* Bounds respect the object's scene placement, orientation and scale.
       Rotation swings the cube corners to about +/-1.063 about its center. */
    Vec low,high;
    object_bounds(&shapes[0],&low,&high);
    check(low.x<high.x && low.y<high.y && low.z<high.z,"bounds span all axes");
    check(fabsf(low.x-(-2.0632f))<.01f && fabsf(high.x-.0632f)<.01f,"x bounds include rotated corners");
    check(fabsf(low.z-(-1.0632f))<.01f && fabsf(high.z-1.0632f)<.01f,"z bounds include rotated corners");
    check(fabsf(low.y-0.f)<.01f && fabsf(high.y-1.7f)<.01f,"vertical bounds follow position and scale");

    /* Proof rendering draws only the selected object, in every mode. */
    Frame frame;
    check(frame_init(&frame,160,100),"proof frame allocates");
    for (Mode mode=BEAUTY;mode<=NORMAL;mode++) {
        Vec center=scale(add(low,high),.5f);
        float radius=turntable_min_radius(&shapes[2],160,100,1.6f,.2f,.33f)*1.05f;
        render_turntable(&frame,&shapes[2],turntable_camera(center,.37f,.33f,radius,1.6f),mode);
        check(frame_contains(&frame),"proof frame renders the part");
        int foreign=0;
        for (size_t i=0;i<(size_t)frame.width*frame.height;i++)
            if (frame.owner[i]!=0 && frame.owner[i]!=1) foreign++;
        check(foreign==0,"proof owner buffer only contains the chosen object");
    }
    frame_destroy(&frame);

    /* Full pipeline still renders a scene after the refactor. */
    Scene scene={0};
    check(sample_scene(&scene),"sample scene builds");
    Frame full;
    check(frame_init(&full,120,80),"scene frame allocates");
    render(&full,&scene,orbit(.37f,.33f,5.8f,1.6f),BEAUTY,1);
    check(frame_contains(&full),"scene render still fills pixels");
    int highlighted=0;
    for (size_t i=0;i<(size_t)full.width*full.height;i++) if (full.rgb[3*i]==255) highlighted++;
    check(highlighted>0,"selection highlight still works in the main view");
    frame_destroy(&full);
    scene_destroy(&scene);

    mesh_destroy(&cube); mesh_destroy(&octa); mesh_destroy(&rod);
    if (failures) { printf("\n%d check(s) failed\n",failures); return 1; }
    printf("\nAll turntable checks passed\n");
    return 0;
}
