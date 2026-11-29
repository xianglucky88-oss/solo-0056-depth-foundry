#include "foundry.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

static int failures=0;

#define CHECK(condition,message) do { \
    if (!(condition)) { printf("FAIL: %s\n",message); failures++; } \
    else printf("ok: %s\n",message); \
} while (0)

static const char *write_obj(const char *name,const char *text) {
    static char path[512];
    snprintf(path,sizeof(path),"/tmp/foundry-%s-%d.obj",name,(int)getpid());
    FILE *file=fopen(path,"w");
    if (!file) return NULL;
    fputs(text,file);
    fclose(file);
    return path;
}

static bool record_at_label(const Scene *scene,Camera camera,const Frame *frame,const char *group,Checkpoint *checkpoint) {
    for (int y=0;y<frame->height;y++) for (int x=0;x<frame->width;x++) {
        if (!pick_owner(frame,x,y)) continue;
        Checkpoint attempt;
        checkpoint_clear(&attempt);
        if (!checkpoint_record(&attempt,scene,camera,frame,x,y)) continue;
        if (strcmp(attempt.group,group)!=0) continue;
        *checkpoint=attempt;
        return true;
    }
    return false;
}

static void test_group_parsing(void) {
    const char *valid="v 0 0 0\nv 1 0 0\nv 0 1 0\nv 1 1 0\n"
                      "g inspect_a\nf 1 3 2\ng inspect_b\nf 2 3 4\n";
    Mesh mesh={0};
    const char *path=write_obj("valid",valid);
    CHECK(path && mesh_obj(&mesh,path),"OBJ with two inspect groups imports");
    Object object={.mesh=mesh};
    size_t face=0;
    CHECK(object_inspect_face(&object,"inspect_a",&face) && face==0,"inspect_a resolves to its single face");
    CHECK(object_inspect_face(&object,"inspect_b",&face) && face==1,"inspect_b resolves to its single face");
    CHECK(!object_inspect_face(&object,"plain",&face),"non-inspect group name is rejected");
    mesh_destroy(&mesh);

    const char *duplicate="v 0 0 0\nv 1 0 0\nv 0 1 0\nv 1 1 0\n"
                          "g inspect_dup\nf 1 3 2\ng inspect_dup\nf 2 3 4\n";
    Mesh mesh2={0};
    path=write_obj("dup",duplicate);
    CHECK(path && mesh_obj(&mesh2,path),"OBJ with a repeated inspect group still loads");
    Object object2={.mesh=mesh2};
    CHECK(!object_inspect_face(&object2,"inspect_dup",NULL),"repeated inspect group is invalid");
    CHECK(object_inspect_face(&object2,"inspect_other",NULL)==false,"missing group is invalid");
    mesh_destroy(&mesh2);

    const char *degenerate="v 0 0 0\nv 0 0 0\nv 0 0 0\ng inspect_zero\nf 1 2 3\n";
    Mesh mesh3={0};
    path=write_obj("deg",degenerate);
    CHECK(path && mesh_obj(&mesh3,path),"degenerate triangulated OBJ still loads");
    Object object3={.mesh=mesh3};
    CHECK(!object_inspect_face(&object3,"inspect_zero",NULL),"degenerate inspect face is invalid");
    mesh_destroy(&mesh3);

    const char *malformed="v 0 0 0\nv 1 0 0\nv 0 1 0\ng inspect_ok\nf 1 2\n";
    Mesh mesh4={0};
    path=write_obj("bad",malformed);
    CHECK(!path || !mesh_obj(&mesh4,path),"face without three corners fails the import");
    mesh_destroy(&mesh4);

    const char *positive="v 0 0 0\nv 1 0 0\nv 0 1 0\ng inspect_neg\nf -3 -1 -2\n";
    Mesh mesh5={0};
    path=write_obj("neg",positive);
    CHECK(path && mesh_obj(&mesh5,path),"negative indices import");
    Object object5={.mesh=mesh5};
    CHECK(object_inspect_face(&object5,"inspect_neg",NULL),"negative indices keep the group");
    mesh_destroy(&mesh5);
}

static void test_recording_and_replacement(void) {
    const char *original="v -1 0 -1\nv 1 0 -1\nv 1 0 1\nv -1 0 1\n"
                         "v -1 0.5 -1\nv 1 0.5 -1\nv 1 0.5 1\nv -1 0.5 1\n"
                         "g body\nf 1 3 2\nf 1 4 3\n"
                         "g inspect_top\nf 5 7 6\ng body\nf 5 8 7\n";
    Scene scene={0};
    const char *path=write_obj("a",original);
    CHECK(path && scene_add_obj(&scene,path),"original revision imports");
    Object *object=&scene.objects[scene.count-1];
    CHECK(object->mesh.groups[2] && strcmp(object->mesh.groups[2],"inspect_top")==0,"inspect group survives fitting");

    Frame frame;
    CHECK(frame_init(&frame,760,480),"frame allocates");
    Camera camera=orbit(.37f,.33f,5.8f,1.6f);
    render(&frame,&scene,camera,BEAUTY,0);

    Checkpoint checkpoint;
    checkpoint_clear(&checkpoint);
    CHECK(!checkpoint_record(&checkpoint,&scene,camera,&frame,-1,12),"off-screen click never records");
    CHECK(!checkpoint.active,"off-screen click keeps the (empty) record");
    CHECK(record_at_label(&scene,camera,&frame,"inspect_top",&checkpoint),"click on inspect face records a checkpoint");
    CHECK(checkpoint.active && strcmp(checkpoint.group,"inspect_top")==0,"checkpoint remembers the group");
    /* Every recorded point must lie inside the pixel that was clicked. */
    int mismatches=0, recorded_count=0;
    for (int y=0;y<frame.height;y++) for (int x=0;x<frame.width;x++) {
        if (!pick_owner(&frame,x,y)) continue;
        Checkpoint pixel;
        checkpoint_clear(&pixel);
        if (!checkpoint_record(&pixel,&scene,camera,&frame,x,y)) continue;
        recorded_count++;
        PixelVertex where=project(&frame,camera,camera_space(camera,pixel.point));
        if ((int)floorf(where.x)!=x || (int)floorf(where.y)!=y) mismatches++;
    }
    CHECK(recorded_count>0 && mismatches==0,"recorded points lie inside the clicked pixel");

    Vec recorded=checkpoint.point;
    float bary[3]={checkpoint.bary[0],checkpoint.bary[1],checkpoint.bary[2]};

    /* A background click must not disturb the record. */
    Checkpoint untouched=checkpoint;
    CHECK(!checkpoint_record(&untouched,&scene,camera,&frame,1,1),"background click does not record");
    CHECK(untouched.active && memcmp(untouched.bary,bary,sizeof(bary))==0,"background click keeps the previous record");

    /* A face tagged with an invalid inspect group (here duplicated) must not
     * overwrite the record either. */
    const char *ambiguous="v -1 0 -1\nv 1 0 -1\nv 1 0 1\nv -1 0 1\n"
                          "g inspect_top\nf 1 3 2\ng inspect_top\nf 1 4 3\n";
    Scene other={0};
    const char *ambiguous_path=write_obj("amb",ambiguous);
    if (ambiguous_path && scene_add_obj(&other,ambiguous_path)) {
        Frame frame2;
        frame_init(&frame2,760,480);
        render(&frame2,&other,camera,BEAUTY,0);
        Checkpoint keep;
        checkpoint_clear(&keep);
        keep.active=true;
        keep.object=0;
        keep.bary[0]=.5f; keep.bary[1]=.25f; keep.bary[2]=.25f;
        strcpy(keep.group,"keep_me");
        Checkpoint before=keep;
        bool any=checkpoint_record(&keep,&other,camera,&frame2,380,240);
        CHECK(!any && memcmp(&keep,&before,sizeof(keep))==0,"invalid inspect group leaves the record untouched");
        frame_destroy(&frame2);
    }
    scene_destroy(&other);

    const char *revised="v 0 0.5 1\nv 2 0.5 1\nv 0 1.5 1\n"
                        "v 0 0 0\nv 2 0 0\nv 2 0 2\nv 0 0 2\n"
                        "g inspect_top\nf 1 3 2\ng body\nf 4 6 5\nf 4 7 6\n";
    const char *revised_path=write_obj("b",revised);
    CHECK(revised_path && scene_replace_obj(&scene,checkpoint.object,revised_path,checkpoint.group),"revision replaces the object");
    CHECK(checkpoint_update(&checkpoint,&scene),"checkpoint follows the inspect face into the revision");
    float ratio[3];
    for (int i=0;i<3;i++) ratio[i]=checkpoint.bary[i];
    CHECK(fabsf(ratio[0]-bary[0])<1e-4f && fabsf(ratio[1]-bary[1])<1e-4f && fabsf(ratio[2]-bary[2])<1e-4f,"area ratios persist across the revision");
    CHECK(!checkpoint_visible(&scene,&checkpoint,camera),"stale view no longer sees the moved face");

    Camera recovered=camera;
    CHECK(checkpoint_recover(&scene,&checkpoint,&recovered),"recovery finds a visible angle");
    CHECK(checkpoint_visible(&scene,&checkpoint,recovered),"recovered camera sees the checkpoint");
    PixelVertex projected=project(&frame,recovered,camera_space(recovered,checkpoint.point));
    CHECK(fabsf(projected.x-frame.width*.5f)<0.5f && fabsf(projected.y-frame.height*.5f)<0.5f,"recovered checkpoint sits on the centre line");
    /* The turn is measured from the camera held after the revision. */
    Vec before=subtract(camera.eye,checkpoint.point), after=subtract(recovered.eye,checkpoint.point);
    Vec turn_before=before, turn_after=after;
    (void)recorded;
    CHECK(fabsf(before.y-after.y)<1e-3f,"recovery keeps eye height");
    CHECK(fabsf(sqrtf(dot(before,before))-sqrtf(dot(after,after)))<1e-3f,"recovery keeps distance");
    Vec r0={turn_before.x,0,turn_before.z}, r1={turn_after.x,0,turn_after.z};
    float turn=acosf(fmaxf(-1,fminf(1,dot(unit(r0),unit(r1)))))*180.0f/(float)M_PI;
    CHECK(turn<=90.0f+1e-3f,"recovery turn stays within ninety degrees");

    /* A replacement whose inspect group is unusable must leave everything alone. */
    const char *bad_revision="v 0 0 0\nv 1 0 0\nv 0 1 0\ng inspect_top\nf 1 2 3\ng inspect_top\nf 2 3 1\n";
    size_t faces_before=scene.objects[checkpoint.object].mesh.count;
    Vec point_before=checkpoint.point;
    const char *bad=write_obj("badrev",bad_revision);
    CHECK(!scene_replace_obj(&scene,checkpoint.object,bad,"inspect_top"),"duplicate inspect revision is rejected");
    CHECK(scene.objects[checkpoint.object].mesh.count==faces_before,"rejected revision keeps the old mesh");
    CHECK(memcmp(&checkpoint.point,&point_before,sizeof(Vec))==0,"rejected revision keeps the checkpoint");
    CHECK(!scene_replace_obj(&scene,checkpoint.object,"/nonexistent.obj","inspect_top"),"unreadable revision is rejected");

    frame_destroy(&frame);
    scene_destroy(&scene);
}

static void test_occlusion(void) {
    const char *target="v -1 0 -1\nv 1 0 -1\nv 1 0 1\nv -1 0 1\ng inspect_t\nf 1 3 2\ng body\nf 1 4 3\n";
    const char *wall="v -3 0 -0.2\nv 3 0 -0.2\nv 3 4 -0.2\nv -3 4 -0.2\ng body\nf 1 2 3\nf 1 3 4\n";
    Scene scene={0};
    const char *target_path=write_obj("target",target);
    CHECK(target_path && scene_add_obj(&scene,target_path),"occlusion target imports");
    Object blocker={.scale=1,.color={200,100,100},.name="blocker"};
    const char *wall_path=write_obj("wall",wall);
    CHECK(wall_path && mesh_obj(&blocker.mesh,wall_path),"occluder mesh imports");
    blocker.position=(Vec){0,0,1.2f};
    scene.objects[scene.count++]=blocker;

    Checkpoint checkpoint={0};
    checkpoint.active=true;
    checkpoint.object=0;
    checkpoint.bary[0]=.3f; checkpoint.bary[1]=.3f; checkpoint.bary[2]=.4f;
    strcpy(checkpoint.group,"inspect_t");
    CHECK(checkpoint_update(&checkpoint,&scene),"occlusion checkpoint resolves");

    Vec eye={0,3.0f,4.0f};
    Vec forward=unit(subtract(checkpoint.point,eye));
    Vec right=unit(cross(forward,(Vec){0,1,0}));
    Camera camera={eye,right,cross(right,forward),forward,.2f,1.6f};
    CHECK(!checkpoint_visible(&scene,&checkpoint,camera),"blocker hides the checkpoint");

    Camera recovered=camera;
    CHECK(checkpoint_recover(&scene,&checkpoint,&recovered),"recovery works around an occluder");
    CHECK(checkpoint_visible(&scene,&checkpoint,recovered),"recovered angle is unoccluded");
    scene_destroy(&scene);
}

static void test_vertical(void) {
    const char *up="v -1 0.5 -1\nv 1 0.5 -1\nv 1 0.5 1\nv -1 0.5 1\ng inspect_up\nf 1 3 2\ng body\nf 1 4 3\n";
    Scene scene={0};
    const char *path=write_obj("up",up);
    CHECK(path && scene_add_obj(&scene,path),"horizontal checkpoint face imports");
    Checkpoint checkpoint={0};
    checkpoint.active=true; checkpoint.object=0;
    checkpoint.bary[0]=.33f; checkpoint.bary[1]=.33f; checkpoint.bary[2]=.34f;
    strcpy(checkpoint.group,"inspect_up");
    CHECK(checkpoint_update(&checkpoint,&scene),"vertical checkpoint resolves");

    Vec eye=add(checkpoint.point,(Vec){0,3.5f,0});
    Vec forward=unit(subtract(checkpoint.point,eye));
    Vec right=unit(cross(forward,(Vec){0,1,0}));
    if (dot(right,right)<1e-8f) right=(Vec){1,0,0};
    Camera camera={eye,right,cross(right,forward),forward,.2f,1.6f};
    Camera recovered=camera;
    CHECK(checkpoint_recover(&scene,&checkpoint,&recovered),"straight-above camera aligns in place");
    CHECK(fabsf(recovered.eye.x-eye.x)<1e-5f && fabsf(recovered.eye.z-eye.z)<1e-5f,"straight-above recovery does not rotate");
    CHECK(dot(unit(recovered.right),unit(camera.right))>0.99f,"straight-above recovery keeps screen-right direction");

    /* Outside the trochoid limit the yaw is non-zero and only the current
       position is considered. */
    Vec tilted=add(checkpoint.point,(Vec){.4f,3.5f,0});
    forward=unit(subtract(checkpoint.point,tilted));
    right=unit(cross(forward,(Vec){0,1,0}));
    Camera tilted_camera={tilted,right,cross(right,forward),forward,.2f,1.6f};
    Camera tilted_recovered=tilted_camera;
    CHECK(checkpoint_recover(&scene,&checkpoint,&tilted_recovered),"non-vertical camera still aligns");
    CHECK(fabsf(tilted_recovered.eye.x-tilted.x)<1e-5f && fabsf(tilted_recovered.eye.z-tilted.z)<1e-5f,"near-vertical recovery only realigns");
    scene_destroy(&scene);
}

static void test_near_clip(void) {
    const char *plane="v -1 0.5 -1\nv 1 0.5 -1\nv 1 0.5 1\nv -1 0.5 1\ng inspect_up\nf 1 3 2\ng body\nf 1 4 3\n";
    Scene scene={0};
    const char *path=write_obj("clip",plane);
    CHECK(path && scene_add_obj(&scene,path),"near-clip fixture imports");
    Checkpoint checkpoint={0};
    checkpoint.active=true; checkpoint.object=0;
    checkpoint.bary[0]=.33f; checkpoint.bary[1]=.33f; checkpoint.bary[2]=.34f;
    strcpy(checkpoint.group,"inspect_up");
    CHECK(checkpoint_update(&checkpoint,&scene),"near-clip checkpoint resolves");

    /* Place the eye barely above the point, so the point falls inside the
       near plane (0.2) and must not count as visible. */
    Vec eye=add(checkpoint.point,(Vec){0,.1f,0});
    Vec forward=unit(subtract(checkpoint.point,eye));
    Vec right=unit(cross(forward,(Vec){0,1,0}));
    if (dot(right,right)<1e-8f) right=(Vec){1,0,0};
    Camera camera={eye,right,cross(right,forward),forward,.2f,1.6f};
    CHECK(!checkpoint_visible(&scene,&checkpoint,camera),"point inside the near plane is not visible");

    Camera recovered=camera;
    bool ok=checkpoint_recover(&scene,&checkpoint,&recovered);
    CHECK(!ok || checkpoint_visible(&scene,&checkpoint,recovered),"recovery never accepts a near-clipped point");
    scene_destroy(&scene);
}

int main(void) {
    test_group_parsing();
    test_recording_and_replacement();
    test_occlusion();
    test_vertical();
    test_near_clip();
    if (failures) { printf("%d failure(s)\n",failures); return 1; }
    printf("all checkpoint tests passed\n");
    return 0;
}
