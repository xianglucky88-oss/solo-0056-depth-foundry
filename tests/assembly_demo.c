#include "foundry.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures=0, checks=0;

static void check(bool condition,const char *message) {
    checks++;
    if (condition) printf("  ok  %s\n",message);
    else { failures++; printf("FAIL  %s\n",message); }
}

static bool close_d(double a,double b,double eps) { return fabs(a-b)<=eps; }
static bool close_v(DVec a,DVec b,double eps) {
    return close_d(a.x,b.x,eps) && close_d(a.y,b.y,eps) && close_d(a.z,b.z,eps);
}
static size_t index_of(const Scene *scene,const char *name) {
    for (size_t i=0;i<scene->count;i++)
        if (scene->nodes[i].active && strcmp(scene->nodes[i].name,name)==0) return i;
    return (size_t)-1;
}

/* Snapshot all nonzero-area world triangles of a node. */
static DVec (*snapshot(const Scene *scene,size_t node,size_t *out))[3] {
    size_t n=scene->nodes[node].mesh.count;
    DVec (*points)[3]=malloc(n*sizeof(*points));
    for (size_t i=0;i<n;i++) node_world_face_d(scene,node,i,points[i]);
    *out=n;
    return points;
}
static bool same_snapshot(const Scene *scene,size_t node,DVec (*before)[3],size_t n,double eps) {
    for (size_t i=0;i<n;i++) {
        DVec after[3];
        node_world_face_d(scene,node,i,after);
        for (int v=0;v<3;v++) if (!close_v(before[i][v],after[v],eps)) return false;
    }
    return true;
}

static Scene make_box_scene(void) {
    Scene scene;
    scene_init(&scene);
    size_t mover=scene_add_node(&scene,"Mover",(Color){200,120,90});
    mesh_box(&scene.nodes[mover].mesh,1,1,1);
    scene.nodes[mover].local=(XForm){mat_identity(),{0,0.5,0}};
    size_t wall=scene_add_node(&scene,"Wall",(Color){90,120,200});
    mesh_box(&scene.nodes[wall].mesh,1,1,1);
    scene.nodes[wall].local=(XForm){mat_identity(),{0,0.5,2.5}};
    scene_update(&scene);
    return scene;
}

static void section(const char *title) { printf("\n== %s ==\n",title); }

static void test_reparent_preserves_geometry(void) {
    section("reparent preserves appearance, origin and axes across rotated/scaled parents");
    Scene scene;
    sample_scene(&scene);
    size_t bracket=index_of(&scene,"Tilted bracket");
    size_t plate=index_of(&scene,"Nameplate");
    size_t shell=index_of(&scene,"Outer shell");
    size_t baffle=index_of(&scene,"Thin baffle");

    size_t n1,n2;
    DVec (*b0)[3]=snapshot(&scene,bracket,&n1);
    DVec (*p0)[3]=snapshot(&scene,plate,&n2);
    DVec origin0=scene.nodes[bracket].world.t;
    DVec axes0[3]; for (int a=0;a<3;a++) axes0[a]=node_axis(&scene,bracket,a);
    DVec shell_before=scene.nodes[shell].world.t;
    DVec baffle_before=scene.nodes[baffle].world.t;

    check(scene_reparent(&scene,bracket,shell),"reparent tilted bracket under rotated, non-uniform shell");
    check(scene.nodes[bracket].parent==(int)shell,"parent pointer updated");
    check(close_v(scene.nodes[bracket].world.t,origin0,1e-10),"bracket world origin unchanged");
    check(same_snapshot(&scene,bracket,b0,n1,1e-9),"bracket world triangles unchanged");
    check(same_snapshot(&scene,plate,p0,n2,1e-9),"nameplate subtree geometry unchanged");
    for (int a=0;a<3;a++)
        check(close_v(node_axis(&scene,bracket,a),axes0[a],1e-10),"bracket edit axis direction unchanged");
    check(close_v(scene.nodes[shell].world.t,shell_before,1e-12),"outside shell stays put");
    check(close_v(scene.nodes[baffle].world.t,baffle_before,1e-12),"outside baffle stays put");
    free(b0); free(p0);

    check(!scene_reparent(&scene,bracket,bracket),"reparent to itself rejected");
    check(!scene_reparent(&scene,shell,bracket),"reparent ancestor under descendant rejected");
    check(scene.nodes[shell].parent==-1,"rejected reparent leaves hierarchy unchanged");

    size_t n3; DVec (*before)[3]=snapshot(&scene,plate,&n3);
    check(scene_detach(&scene,plate),"detach nameplate to root");
    check(scene.nodes[plate].parent==-1,"nameplate is now a root");
    check(same_snapshot(&scene,plate,before,n3,1e-9),"detach keeps nameplate geometry fixed");
    free(before);
    scene_destroy(&scene);
}

static void test_edits(void) {
    section("local-axis translate, rigid rotate and single-axis scale");
    Scene scene; sample_scene(&scene);
    size_t bracket=index_of(&scene,"Tilted bracket");
    size_t plate=index_of(&scene,"Nameplate");

    DVec axis=node_axis(&scene,bracket,1);
    DVec origin_before=scene.nodes[bracket].world.t;
    DVec plate_before=scene.nodes[plate].world.t;
    check(edit_translate(&scene,bracket,1,0.4),"translate along current world axis");
    check(close_v(scene.nodes[bracket].world.t,
                  dadd(origin_before,dmul(axis,0.4)),1e-9),"origin moved along its own axis");
    check(close_v(dsub(scene.nodes[plate].world.t,plate_before),
                  dmul(axis,0.4),1e-9),"child part follows the same translation");

    DVec p0=scene.nodes[plate].world.t;
    DVec u=node_axis(&scene,plate,0);
    DVec before[3]; node_world_face_d(&scene,plate,0,before);
    double factor=1.5;
    check(edit_scale_axis(&scene,plate,0,factor),"single-axis scale by positive multiplier");
    check(close_d(ddot(dsub(scene.nodes[plate].world.t,p0),u),0,1e-9),
          "origin itself does not move under scaling");
    /* A scaled mesh vertex: its displacement from the origin changes only by its
       projection onto the chosen axis; the perpendicular component is intact. */
    DVec after[3]; node_world_face_d(&scene,plate,0,after);
    bool projection_ok=true, perpendicular_ok=true;
    for (int v=0;v<3;v++) {
        DVec rb=dsub(before[v],p0), ra=dsub(after[v],p0);
        DVec perp_b=dsub(rb,dmul(u,ddot(rb,u)));
        DVec perp_a=dsub(ra,dmul(u,ddot(ra,u)));
        if (!close_d(ddot(ra,u),factor*ddot(rb,u),1e-9)) projection_ok=false;
        if (!close_v(perp_a,perp_b,1e-9)) perpendicular_ok=false;
    }
    check(projection_ok,"displacement projection on the axis scales by the multiplier");
    check(perpendicular_ok,"perpendicular displacement components are unchanged");

    check(!edit_scale_axis(&scene,plate,2,0),"zero scale rejected");
    check(!edit_scale_axis(&scene,plate,2,-2),"negative scale rejected");
    check(fabs(mat_determinant(scene.nodes[plate].world.a))>1e-12,"transform stays invertible after rejection");

    DVec center=scene.nodes[bracket].world.t;
    DVec spin=node_axis(&scene,bracket,2);
    check(edit_rotate(&scene,bracket,2,0.7),"rigid rotation about axis through origin");
    check(close_v(scene.nodes[bracket].world.t,center,1e-9),"rotation keeps the origin fixed");
    check(close_v(node_axis(&scene,bracket,2),spin,1e-9),"rotation axis itself stays fixed");
    scene_destroy(&scene);
}

static void test_trial_contacts(void) {
    section("trial assembly: first contact, thin baffle, edge touch, initial contact");

    /* Two unit cubes (half extent 0.5): mover far face at z=0.5, wall near
       face at z=2.0, so the separating gap is 1.5. */
    Scene s1=make_box_scene();
    size_t mover=index_of(&s1,"Mover"), wall=index_of(&s1,"Wall");
    TrialResult r=scene_trial(&s1,mover,2,4.0);
    check(r.contact && !r.already,"contact reported before the full distance");
    check(close_d(r.distance,1.5,1e-7),"stops exactly at first contact (gap 1.5)");
    check(r.hit_count==1 && r.hit[0]==wall,"first hit object identified");
    check(r.distance<=4.0,"stop lies on the requested travel");
    trial_apply(&s1,&r,mover,2,4.0);
    check(close_d(s1.nodes[mover].world.t.z,1.5,1e-7),"applied translation reaches the contact");
    TrialResult again=scene_trial(&s1,mover,2,1.0);
    check(again.already && again.distance==0,"already in contact: keep position and flag it");
    check(again.hit_count>0,"already-contacting objects are named");
    scene_destroy(&s1);

    /* Thin baffle: a long sweep that would pass through it must still stop. */
    Scene s2; scene_init(&s2);
    size_t cube=scene_add_node(&s2,"Cube",(Color){200,100,100});
    mesh_box(&s2.nodes[cube].mesh,1,1,1);
    s2.nodes[cube].local=(XForm){mat_identity(),{0,0.5,0}};
    size_t thin=scene_add_node(&s2,"Thin baffle",(Color){120,120,220});
    mesh_plate(&s2.nodes[thin].mesh,4,4,0.02);
    s2.nodes[thin].local=(XForm){mat_identity(),{0,0.5,3.0}};
    scene_update(&s2);
    TrialResult rt=scene_trial(&s2,cube,2,10.0);
    check(rt.contact,"long sweep does not tunnel through the thin baffle");
    check(close_d(rt.distance,2.49,1e-7),"stops at the baffle near face instead of passing beyond it");
    check(rt.hit[0]==thin,"baffle is reported as the hit object");
    scene_destroy(&s2);

    /* Edge touch: offset cubes whose closest features are parallel edges. */
    Scene s3=make_box_scene();
    size_t mv=index_of(&s3,"Mover"), wl=index_of(&s3,"Wall");
    s3.nodes[mv].local=(XForm){mat_identity(),{1,0.5,0}};
    s3.nodes[wl].local=(XForm){mat_identity(),{1,0.5,2.5}};
    scene_update(&s3);
    TrialResult re=scene_trial(&s3,mv,2,3.0);
    check(re.contact,"edge-to-edge sweep still registers contact");
    check(close_d(re.distance,1.5,1e-7),"edge contact stops at the separating distance");
    scene_destroy(&s3);

    /* No contact: full distance is used. */
    Scene s4=make_box_scene();
    mv=index_of(&s4,"Mover");
    TrialResult rn=scene_trial(&s4,mv,1,1.0);
    check(!rn.contact && rn.traveled_full,"moving along a free axis finds no contact");
    check(close_d(rn.distance,1.0,1e-12),"full requested distance is traveled");
    scene_destroy(&s4);
}

static void test_reparented_trial_and_pick(void) {
    section("reparented nameplate hits the baffle; picking follows actual geometry");
    Scene scene; sample_scene(&scene);
    size_t bracket=index_of(&scene,"Tilted bracket");
    size_t plate=index_of(&scene,"Nameplate");
    size_t shell=index_of(&scene,"Outer shell");
    size_t baffle=index_of(&scene,"Thin baffle");

    check(scene_reparent(&scene,bracket,shell),"move bracket subtree under the shell");

    /* Ray through the nameplate origin returns the nameplate after reparenting. */
    DVec origin=scene.nodes[plate].world.t;
    Ray ray={dadd(origin,(DVec){0,0,-4}),{0,0,1}};
    size_t picked=pick_ray(&scene,ray);
    check(picked==plate,"ray pick follows post-reparent world geometry (nameplate)");

    /* Drive the bracket along its current X axis toward the baffle and confirm
       a real first contact with an outside object. */
    TrialResult r=scene_trial(&scene,bracket,0,6.0);
    check(r.contact,"trial of the reparented bracket subtree reaches an outside part");
    bool hits_baffle=false;
    for (size_t i=0;i<r.hit_count;i++) if (r.hit[i]==baffle) hits_baffle=true;
    check(hits_baffle,"the thin baffle is among the first-contact objects");
    check(r.distance>0 && r.distance<=6.0,"reported travel is within the requested span");

    DVec saved=scene.nodes[baffle].world.t;
    trial_apply(&scene,&r,bracket,0,6.0);
    check(close_v(scene.nodes[baffle].world.t,saved,1e-12),"outside objects remain in place after trial");
    /* Picking still resolves the moved nameplate. */
    DVec now=scene.nodes[plate].world.t;
    Ray ray2={dadd(now,(DVec){0,0,-4}),{0,0,1}};
    check(pick_ray(&scene,ray2)==plate,"picking still finds the moved nameplate");

    /* Camera reset: rebuild a camera and render the unchanged assembly to PPM. */
    Frame frame;
    check(frame_init(&frame,320,240),"frame allocated for post-reset render");
    Camera camera=orbit(0.37,0.33,5.8,1.6);
    render(&frame,&scene,camera,BEAUTY,0);
    check(write_ppm(&frame,"/tmp/assembly_after_trial.ppm"),"assembly rendered after camera reset");
    frame_destroy(&frame);
    scene_destroy(&scene);
}

static void test_simultaneous_contact(void) {
    section("simultaneous first contact reports every object involved");
    Scene scene; scene_init(&scene);
    size_t mover=scene_add_node(&scene,"Mover",(Color){200,120,90});
    mesh_box(&scene.nodes[mover].mesh,1,1,1);
    scene.nodes[mover].local=(XForm){mat_identity(),{0,0.5,0}};
    /* Two equidistant walls ahead, symmetric about the mover's X axis. */
    size_t left=scene_add_node(&scene,"Left wall",(Color){90,120,200});
    mesh_box(&scene.nodes[left].mesh,1,1,1);
    scene.nodes[left].local=(XForm){mat_identity(),{-1,0.5,2.5}};
    size_t right=scene_add_node(&scene,"Right wall",(Color){90,200,120});
    mesh_box(&scene.nodes[right].mesh,1,1,1);
    scene.nodes[right].local=(XForm){mat_identity(),{1,0.5,2.5}};
    scene_update(&scene);

    TrialResult r=scene_trial(&scene,mover,2,4.0);
    check(r.contact && !r.already,"symmetric sweep makes contact");
    check(close_d(r.distance,1.5,1e-7),"both walls share the same first-contact distance");
    bool has_left=false, has_right=false;
    for (size_t i=0;i<r.hit_count;i++) {
        if (r.hit[i]==left) has_left=true;
        if (r.hit[i]==right) has_right=true;
    }
    check(has_left && has_right && r.hit_count==2,"both simultaneously touched objects are named");
    scene_destroy(&scene);
}

static void test_nameplate_own_axis_trial(void) {
    section("reparented nameplate edge first meets a thin baffle on its own axis");
    Scene scene; scene_init(&scene);
    /* Rotated, non-uniformly scaled new parent. */
    size_t shell=scene_add_node(&scene,"Shell",(Color){240,140,91});
    mesh_box(&scene.nodes[shell].mesh,1.6,1.6,1.6);
    Mat3 srot=mat_mul(mat_rotation((DVec){0,1,0},0.4),mat_rotation((DVec){0,0,1},0.2));
    Mat3 scl=mat_identity(); scl.m[0][0]=1.3; scl.m[1][1]=0.7; scl.m[2][2]=1.1;
    scene.nodes[shell].local=(XForm){mat_mul(srot,scl),(DVec){-1.2,0.9,0.2}};

    /* Tilted bracket carrying the nameplate. */
    size_t bracket=scene_add_node(&scene,"Bracket",(Color){83,197,177});
    mesh_box(&scene.nodes[bracket].mesh,0.4,1.6,0.4);
    scene.nodes[bracket].local=(XForm){mat_rotation((DVec){0,0,1},0.5),(DVec){0.8,1.0,0.4}};
    size_t plate=scene_add_node(&scene,"Nameplate",(Color){235,210,120});
    mesh_box(&scene.nodes[plate].mesh,0.9,0.32,0.12);
    scene.nodes[plate].local=(XForm){mat_identity(),(DVec){0,1.0,0}};
    scene.nodes[bracket].children[scene.nodes[bracket].child_count++]=(int)plate;
    scene.nodes[plate].parent=(int)bracket;

    /* Thin baffle placed ahead of the nameplate along its current local X. */
    size_t baffle=scene_add_node(&scene,"Baffle",(Color){150,160,220});
    mesh_plate(&scene.nodes[baffle].mesh,2.5,2.5,0.02);
    scene_update(&scene);
    DVec u=node_axis(&scene,plate,0);
    DVec ahead=dadd(scene.nodes[plate].world.t,dmul(u,2.2));
    scene.nodes[baffle].local=(XForm){mat_rotation((DVec){0,1,0},0.3),ahead};
    scene_update(&scene);

    check(scene_reparent(&scene,bracket,shell),"reparent tilted bracket under the shell");
    DVec u_after=node_axis(&scene,plate,0);
    check(close_v(u_after,u,1e-10),"nameplate current axis is unchanged by reparenting");

    TrialResult r=scene_trial(&scene,plate,0,4.0);
    check(r.contact && !r.already,"the nameplate branch contacts an outside object on its own axis");
    bool hit_baffle=false;
    for (size_t i=0;i<r.hit_count;i++) if (r.hit[i]==baffle) hit_baffle=true;
    check(hit_baffle,"the nameplate edge first meets the thin baffle");
    check(r.distance>0 && r.distance<4.0,"contact occurs before the full distance");

    DVec start=scene.nodes[plate].world.t;
    trial_apply(&scene,&r,plate,0,4.0);
    check(close_v(scene.nodes[plate].world.t,dadd(start,dmul(u_after,r.distance)),1e-9),
          "nameplate moved along its post-reparent current axis");
    Ray ray={dadd(scene.nodes[plate].world.t,(DVec){0,0,-4}),{0,0,1}};
    check(pick_ray(&scene,ray)==plate,"picking still resolves the moved nameplate");
    scene_destroy(&scene);
}

static void test_zero_area_and_internal_contact(void) {
    section("nonzero-area faces only; contacts inside the subtree are ignored");
    Scene scene; scene_init(&scene);
    size_t parent=scene_add_node(&scene,"Parent",(Color){100,150,100});
    mesh_box(&scene.nodes[parent].mesh,1,1,1);
    size_t child=scene_add_node(&scene,"Child",(Color){150,100,150});
    mesh_box(&scene.nodes[child].mesh,0.4,0.4,0.4);
    scene.nodes[child].local=(XForm){mat_identity(),{0,0,0}};   /* overlaps parent */
    scene.nodes[parent].children[0]=(int)child;
    scene.nodes[child].parent=(int)parent;
    size_t target=scene_add_node(&scene,"Target",(Color){180,180,90});
    mesh_box(&scene.nodes[target].mesh,1,1,1);
    scene.nodes[target].local=(XForm){mat_identity(),{0,0.5,5}};
    scene_update(&scene);

    /* The overlapping child must not count as an initial contact. */
    TrialResult r=scene_trial(&scene,parent,2,8.0);
    check(!r.already,"overlap inside the moving subtree does not block the trial");
    check(r.contact && r.hit[0]==target,"only the outside target stops the branch");
    check(close_d(r.distance,4.0,1e-7),"travel measured to the outside contact");
    DVec degenerate[3]={{0,0,0},{1,0,0},{2,0,0}};
    check(!triangle_nonzero(degenerate),"zero-area triangle is ignored");
    DVec solid[3]={{0,0,0},{1,0,0},{0,1,0}};
    check(triangle_nonzero(solid),"nonzero-area triangle accepted");
    scene_destroy(&scene);
}

int main(void) {
    printf("Depth Foundry assembly core — headless verification");
    test_reparent_preserves_geometry();
    test_edits();
    test_trial_contacts();
    test_reparented_trial_and_pick();
    test_simultaneous_contact();
    test_nameplate_own_axis_trial();
    test_zero_area_and_internal_contact();
    printf("\n%d checks, %d failures\n",checks,failures);
    return failures ? 1 : 0;
}
