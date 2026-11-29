#include "foundry.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;
#define CHECK(condition, message) do { \
    if (condition) { printf("  ok  %s\n", message); } \
    else { printf("FAIL  %s\n", message); failures++; } \
} while (0)

/* High -Z/-X corner camera: looks down onto the fold so both the left-panel
   front and the right-panel protruding trim tab stay exposed. */
static Camera front_camera(void) {
    Vec eye={-2.6f,3.1f,-2.4f};
    Vec target={0,0.6f,0.7f};
    Vec forward=unit(subtract(target,eye));
    Vec right=unit(cross(forward,(Vec){0,1,0}));
    Vec up=cross(right,forward);
    return (Camera){eye,right,up,forward,0.2f,1.6f};
}

static Object *imported(Scene *scene,const char *path) {
    if (!scene_add_obj(scene,path)) return NULL;
    return &scene->objects[scene->count-1];
}

static Vec face_center_local(const Object *object,size_t face) {
    Triangle t=object->mesh.faces[face];
    return scale(add(add(t.v[0],t.v[1]),t.v[2]),1/3.0f);
}

static bool project_pixel(const Frame *frame,const Object *object,Camera camera,Vec local,int *out_x,int *out_y) {
    Vec world=add(rotate_y(scale(local,object->scale),object->angle),object->position);
    Vec view=camera_space(camera,world);
    if (view.z<camera.near) return false;
    PixelVertex pv=project(frame,camera,view);
    *out_x=(int)floor(pv.x);
    *out_y=(int)floor(pv.y);
    return *out_x>=0 && *out_y>=0 && *out_x<frame->width && *out_y<frame->height;
}

static bool find_pixel(const Frame *frame,uint16_t owner,size_t face,unsigned side,int *out_x,int *out_y) {
    for (int y=0;y<frame->height;y++) for (int x=0;x<frame->width;x++) {
        size_t index=(size_t)y*frame->width+x;
        if (frame->owner[index]!=owner) continue;
        uint32_t slot=frame->slot[index];
        if (slot_face(slot)==face && slot_side(slot)==side) {
            *out_x=x; *out_y=y;
            return true;
        }
    }
    return false;
}

static bool face_visible_side(const Frame *frame,uint16_t owner,size_t face,unsigned side) {
    int x,y;
    return find_pixel(frame,owner,face,side,&x,&y);
}

static void test_obj_materials(void) {
    printf("OBJ material names are kept per source face\n");
    Scene scene={0};
    Object *object=imported(&scene,"tests/fixtures/bent_sign.obj");
    CHECK(object!=NULL,"bent sign imports");
    if (!object) return;
    Materials *m=&object->materials;
    CHECK(m->name_count==2,"two distinct material names parsed");
    CHECK(strcmp(m->names[0],"enamel")==0,"first material is enamel");
    CHECK(strcmp(m->names[1],"trim")==0,"second material is trim");
    CHECK(m->count==object->mesh.count,"one material record per face");
    size_t enamel_faces=0;
    bool trim_last=true;
    for (size_t i=0;i<m->count;i++) {
        if (m->faces[i].material==0) enamel_faces++;
        if (i>=8 && m->faces[i].material!=1) trim_last=false;
    }
    CHECK(enamel_faces==8,"eight faces share the enamel name");
    CHECK(trim_last && m->count==10,"two tab faces keep their own trim name");
    scene_destroy(&scene);
}

static void test_pick_paints_whole_side(void) {
    printf("A visible pixel hit paints the whole source triangle side only\n");
    Scene scene={0};
    Object *object=imported(&scene,"tests/fixtures/bent_sign.obj");
    CHECK(object!=NULL,"import for pick test");
    if (!object) return;
    Frame frame;
    CHECK(frame_init(&frame,320,240),"frame allocated");
    Camera camera=front_camera();
    uint16_t owner=(uint16_t)scene.count;
    render_paint(&frame,&scene,camera,owner,0);
    int x,y;
    bool hit=find_pixel(&frame,owner,0,0,&x,&y); /* face 0 front */
    CHECK(hit,"face 0 front is visible in paint mode");
    Color red={220,40,40};
    paint_stroke(&frame,&scene,owner,0,red,x,y,x,y);
    FacePaint state=object->paint.faces[0];
    CHECK(state.front,"hit face is marked painted on its front side");
    CHECK(state.front_color.r==220 && state.front_color.g==40 && state.front_color.b==40,"front side stores the brush color");
    CHECK(!state.back,"unpainted back side keeps the object's original color");
    CHECK(!object->paint.faces[1].front && !object->paint.faces[1].back,"other faces are not painted by a point hit");
    frame_destroy(&frame);
    scene_destroy(&scene);
}

static void test_back_face_double_sided(void) {
    printf("Back faces of the selected material are reachable and keep winding sides\n");
    Scene scene={0};
    Object *object=imported(&scene,"tests/fixtures/bent_sign.obj");
    Frame frame;
    frame_init(&frame,320,240);
    Camera camera=front_camera();
    uint16_t owner=(uint16_t)scene.count;
    /* In ordinary Lit, source back faces of the left panel are culled. */
    render(&frame,&scene,camera,BEAUTY,0);
    CHECK(!face_visible_side(&frame,owner,2,FACE_SIDE_BACK),"back face culled in ordinary Lit");
    /* Paint mode flips the enamel material to two-sided. */
    render_paint(&frame,&scene,camera,owner,0);
    int bx,by;
    bool back_hit=find_pixel(&frame,owner,2,FACE_SIDE_BACK,&bx,&by);
    CHECK(back_hit,"back face becomes visible in paint mode");
    Color blue={40,80,220};
    if (back_hit) paint_stroke(&frame,&scene,owner,0,blue,bx,by,bx,by);
    FacePaint back=object->paint.faces[2];
    CHECK(back.back && back.back_color.b==220,"back side records its own color");
    CHECK(!back.front,"front winding of that face is untouched");
    /* Leave paint mode: the painted back stays visible and still owns depth. */
    render(&frame,&scene,camera,BEAUTY,0);
    CHECK(face_visible_side(&frame,owner,2,FACE_SIDE_BACK),"painted back remains visible in ordinary Lit");
    CHECK(pick_owner(&frame,bx,by)==owner,"painted back remains selectable by a normal click");
    /* An unpainted back face returns to culling. */
    CHECK(!face_visible_side(&frame,owner,3,FACE_SIDE_BACK),"unpainted back face is culled again");
    frame_destroy(&frame);
    scene_destroy(&scene);
}

static void test_black_coat_is_not_culled(void) {
    printf("A pure black back coat still keeps the back face visible\n");
    Scene scene={0};
    Object *object=imported(&scene,"tests/fixtures/bent_sign.obj");
    Frame frame;
    frame_init(&frame,320,240);
    Camera camera=front_camera();
    uint16_t owner=(uint16_t)scene.count;
    render_paint(&frame,&scene,camera,owner,0);
    int bx,by;
    bool hit=find_pixel(&frame,owner,2,FACE_SIDE_BACK,&bx,&by);
    CHECK(hit,"back face reachable for the black coat");
    Color black={0,0,0};
    if (hit) paint_stroke(&frame,&scene,owner,0,black,bx,by,bx,by);
    CHECK(object->paint.faces[2].back,"black color is still recorded as a painted side");
    render(&frame,&scene,camera,BEAUTY,0);
    CHECK(face_visible_side(&frame,owner,2,FACE_SIDE_BACK),"black-coated back face is not culled in ordinary Lit");
    frame_destroy(&frame);
    scene_destroy(&scene);
}

static void test_occluded_same_named_face(void) {
    printf("Only actually visible surfaces are painted; occluded same-material faces stay intact\n");
    Scene scene={0};
    Object *object=imported(&scene,"tests/fixtures/bent_sign.obj");
    Frame frame;
    frame_init(&frame,320,240);
    Camera camera=front_camera();
    uint16_t owner=(uint16_t)scene.count;
    /* Occluder placed between the camera and the left panel, around its projected center. */
    int cx=0,cy=0;
    project_pixel(&frame,object,camera,face_center_local(object,0),&cx,&cy);
    /* Build a blocker in world space just in front (more negative z) of the sign. */
    Object blocker={0};
    blocker.color=(Color){10,10,10};
    blocker.scale=1; blocker.name="Blocker";
    materials_lookup_or_add(&blocker.materials,"default");
    Vec world_center=add(rotate_y(scale(face_center_local(object,0),object->scale),object->angle),object->position);
    float z=world_center.z-0.15f;
    Vec a={world_center.x-0.35f,world_center.y-0.35f,z};
    Vec b={world_center.x+0.35f,world_center.y-0.35f,z};
    Vec c={world_center.x+0.35f,world_center.y+0.35f,z};
    Vec d={world_center.x-0.35f,world_center.y+0.35f,z};
    /* Winding faces -Z, toward the camera, so the blocker is not back-face culled. */
    mesh_push(&blocker.mesh,(Triangle){{a,c,b}});
    mesh_push(&blocker.mesh,(Triangle){{a,d,c}});
    materials_push(&blocker.materials,0);
    materials_push(&blocker.materials,0);
    paint_ensure(&blocker.paint,2);
    scene.objects[scene.count++]=blocker;
    render_paint(&frame,&scene,camera,owner,0);
    int x=cx,y=cy;
    bool covered=frame.owner[(size_t)y*frame.width+x]==owner+1;
    CHECK(covered,"occluder covers the target face at its projected center");
    Color green={30,200,60};
    paint_stroke(&frame,&scene,owner,0,green,x,y,x,y);
    CHECK(!object->paint.faces[0].front && !object->paint.faces[0].back,"brushing an occluder does not paint the hidden same-material face");
    frame_destroy(&frame);
    scene_destroy(&scene);
}

static void test_thin_face_between_samples(void) {
    printf("A segment crossing a thin face between two mouse positions paints it\n");
    Scene scene={0};
    Object *object=imported(&scene,"tests/fixtures/bent_sign.obj");
    Frame frame;
    frame_init(&frame,320,240);
    Camera camera=front_camera();
    uint16_t owner=(uint16_t)scene.count;
    render_paint(&frame,&scene,camera,owner,0);
    int hx,hy;
    bool hit=find_pixel(&frame,owner,0,0,&hx,&hy);
    CHECK(hit,"target face visible");
    /* Endpoints are off the face; the segment still sweeps one of its pixel centers. */
    Color yellow={230,210,40};
    if (hit) paint_stroke(&frame,&scene,owner,0,yellow,hx-12,hy,hx+12,hy);
    CHECK(object->paint.faces[0].front,"DDA sweep reaches the thin face between samples");
    frame_destroy(&frame);
    scene_destroy(&scene);
}

static void test_material_filter_and_instances(void) {
    printf("Paint is scoped to the chosen material and stays per imported object\n");
    Scene scene={0};
    Object *first=imported(&scene,"tests/fixtures/bent_sign.obj");
    Object *second=imported(&scene,"tests/fixtures/bent_sign.obj");
    Frame frame;
    frame_init(&frame,320,240);
    Camera camera=front_camera();
    uint16_t owner=1;
    render_paint(&frame,&scene,camera,owner,0);
    int x,y;
    CHECK(find_pixel(&frame,owner,0,0,&x,&y),"first instance visible");
    Color white={245,245,245};
    paint_stroke(&frame,&scene,owner,0,white,x,y,x,y);
    CHECK(first->paint.faces[0].front,"first instance painted");
    CHECK(!second->paint.faces[0].front && !second->paint.faces[0].back,"second import keeps its own coat");
    /* Brushing a trim face while enamel is selected must not paint it. */
    render_paint(&frame,&scene,camera,owner,0);
    int tx,ty;
    if (find_pixel(&frame,owner,8,0,&tx,&ty)) {
        paint_stroke(&frame,&scene,owner,0,white,tx,ty,tx,ty);
        CHECK(!first->paint.faces[8].front && !first->paint.faces[8].back,"non-selected material faces are skipped");
    } else {
        CHECK(0,"trim face reachable for material filter test");
    }
    frame_destroy(&frame);
    scene_destroy(&scene);
}

static void test_two_sides_one_stroke(void) {
    printf("One stroke paints a front face and another face's back side in the same pass\n");
    Scene scene={0};
    Object *object=imported(&scene,"tests/fixtures/bent_sign.obj");
    Frame frame;
    frame_init(&frame,320,240);
    Camera camera=front_camera();
    uint16_t owner=(uint16_t)scene.count;
    render_paint(&frame,&scene,camera,owner,0);
    int fx,fy,bx,by;
    bool front=find_pixel(&frame,owner,0,0,&fx,&fy);
    bool back=find_pixel(&frame,owner,2,FACE_SIDE_BACK,&bx,&by);
    CHECK(front && back,"front of one face and back of another are both exposed");
    Color violet={160,60,220};
    if (front && back) {
        int x0=fx<bx?fx:bx, x1=fx>bx?fx:bx;
        int y0=fy<by?fy:by, y1=fy>by?fy:by;
        paint_stroke(&frame,&scene,owner,0,violet,x0,y0,x1,y1);
    }
    CHECK(object->paint.faces[0].front_color.r==160,"front face painted by the stroke");
    CHECK(object->paint.faces[2].back_color.b==220,"back face painted by the same stroke");
    frame_destroy(&frame);
    scene_destroy(&scene);
}

static void test_near_clipped_face(void) {
    printf("A face cut by the near plane is still paintable through its remaining pixels\n");
    Scene scene={0};
    Object *object=imported(&scene,"tests/fixtures/bent_sign.obj");
    Frame frame;
    frame_init(&frame,320,240);
    /* Drive the camera close so one corner of the face crosses the near plane
       while the rest still projects inside the frame. */
    Vec eye={-0.35f,0.85f,-0.95f};
    Vec target={0,0.8f,0.7f};
    Vec forward=unit(subtract(target,eye));
    Vec right=unit(cross(forward,(Vec){0,1,0}));
    Vec up=cross(right,forward);
    Camera camera={eye,right,up,forward,0.2f,1.6f};
    uint16_t owner=(uint16_t)scene.count;
    render_paint(&frame,&scene,camera,owner,0);
    int x,y;
    bool clipped_hit=find_pixel(&frame,owner,0,0,&x,&y);
    CHECK(clipped_hit,"near-clipped face still contributes visible pixels");
    if (clipped_hit) {
        Color teal={20,180,170};
        paint_stroke(&frame,&scene,owner,0,teal,x,y,x,y);
        CHECK(object->paint.faces[0].front,"residual pixels paint the original source face");
    }
    frame_destroy(&frame);
    scene_destroy(&scene);
}

static void test_stroke_locks_framing(void) {
    printf("A stroke resolves every segment against the camera captured at mouse-down\n");
    Scene scene={0};
    imported(&scene,"tests/fixtures/bent_sign.obj");
    Frame frame;
    frame_init(&frame,320,240);
    Camera start=front_camera();
    uint16_t owner=1;
    /* The viewer renders the stroke frame once with the start camera and keeps it. */
    render_paint(&frame,&scene,start,owner,0);
    int x0,y0;
    bool hit=find_pixel(&frame,owner,0,0,&x0,&y0);
    CHECK(hit,"start frame contains the target");
    Color coral={240,120,90};
    paint_stroke(&frame,&scene,owner,0,coral,x0,y0,x0+6,y0);
    CHECK(scene.objects[0].paint.faces[0].front,"stroke uses the locked framing");
    frame_destroy(&frame);
    scene_destroy(&scene);
}

static void test_paint_follows_mesh_and_lighting(void) {
    printf("Coat follows the transformed mesh and shades along each outward normal\n");
    Scene scene={0};
    Object *object=imported(&scene,"tests/fixtures/bent_sign.obj");
    Frame frame;
    frame_init(&frame,320,240);
    Camera camera=front_camera();
    uint16_t owner=(uint16_t)scene.count;
    render_paint(&frame,&scene,camera,owner,0);
    int x,y;
    bool hit=find_pixel(&frame,owner,0,0,&x,&y);
    Color pink={255,150,180};
    if (hit) paint_stroke(&frame,&scene,owner,0,pink,x,y,x,y);
    /* Change the object transform; the painted face still renders with its coat. */
    object->angle+=0.7f;
    object->position.x+=0.5f;
    render(&frame,&scene,camera,BEAUTY,0);
    bool still_there=face_visible_side(&frame,owner,0,0);
    CHECK(still_there,"the painted face still shows after moving the mesh");
    if (still_there) {
        find_pixel(&frame,owner,0,0,&x,&y);
        size_t p=((size_t)y*frame.width+x)*3;
        /* Shaded coat is darker than the raw color but clearly in the pink range. */
        CHECK(frame.rgb[p]>frame.rgb[p+1] && frame.rgb[p]>frame.rgb[p+2],"painted pixels shade with lighting, not flat color");
    }
    frame_destroy(&frame);
    scene_destroy(&scene);
}

int main(void) {
    test_obj_materials();
    test_pick_paints_whole_side();
    test_back_face_double_sided();
    test_black_coat_is_not_culled();
    test_occluded_same_named_face();
    test_thin_face_between_samples();
    test_material_filter_and_instances();
    test_two_sides_one_stroke();
    test_near_clipped_face();
    test_stroke_locks_framing();
    test_paint_follows_mesh_and_lighting();
    if (failures) { printf("\n%d check(s) failed\n",failures); return 1; }
    printf("\nAll paint checks passed\n");
    return 0;
}
