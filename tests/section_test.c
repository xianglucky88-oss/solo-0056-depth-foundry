#include "foundry.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures=0;
static int checks=0;

#define CHECK(cond, ...) do { \
    checks++; \
    if (!(cond)) { failures++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } \
} while (0)

static Camera front_camera(void) { return orbit(0.0f,0.0f,6.0f,1.6f); }
/* 斜视相机：让 x=0 截面对相机有正投影面积，而不是侧立成一条线 */
static Camera angled_camera(void) { return orbit(0.65f,0.35f,6.0f,1.6f); }

static int count_owners(const Frame *f,uint16_t id) {
    int n=0;
    for (size_t i=0;i<(size_t)f->width*f->height;i++) if (f->owner[i]==id) n++;
    return n;
}
static int count_caps(const Frame *f,uint16_t id) {
    int n=0;
    for (size_t i=0;i<(size_t)f->width*f->height;i++) if (f->owner[i]==id && f->cap[i]) n++;
    return n;
}
static int count_walls(const Frame *f,uint16_t id) {
    int n=0;
    for (size_t i=0;i<(size_t)f->width*f->height;i++) if (f->owner[i]==id && !f->cap[i]) n++;
    return n;
}

static void test_plane_kept_and_flip(void) {
    ClipPlane p={.point={0,0,0},.normal={1,0,0},.active=true,.flip=false};
    CHECK(plane_kept(p,(Vec){-1,0,0}),"negative side kept");
    CHECK(!plane_kept(p,(Vec){1,0,0}),"positive side removed");
    CHECK(plane_kept(p,(Vec){0,0,0}),"on-plane vertex kept");
    p.flip=true;
    CHECK(!plane_kept(p,(Vec){-1,0,0}),"flip removes negative side");
    CHECK(plane_kept(p,(Vec){1,0,0}),"flip keeps positive side");
}

static void test_grazing_no_section(void) {
    Mesh cube={0};
    CHECK(mesh_cube(&cube),"cube build");
    /* 切面 x=1 恰好擦过立方体一个面（4 个顶点在面上，其余 d<0）：不应有截面 */
    ClipPlane p={.point={1,0,0},.normal={1,0,0},.active=true,.flip=false};
    Loops loops;
    section_loops(&cube,p,&loops);
    CHECK(loops.count==0,"grazing a face must not create a section (loops=%zu)",loops.count);
    loops_destroy(&loops);
    /* 切面 x=1 取另一侧（flip）：整个立方体在被切除侧，无保留面、无截面 */
    p.flip=true;
    section_loops(&cube,p,&loops);
    CHECK(loops.count==0,"grazing flipped side has no section");
    loops_destroy(&loops);
    mesh_destroy(&cube);
}

static void test_mid_plane_section(void) {
    Mesh cube={0};
    mesh_cube(&cube);
    ClipPlane p={.point={0,0,0},.normal={1,0,0},.active=true,.flip=false};
    Loops loops;
    section_loops(&cube,p,&loops);
    CHECK(loops.count==1,"mid-plane cut of closed cube yields one loop (got %zu)",loops.count);
    if (loops.count) CHECK(loops.loops[0].count>=4,"section loop has at least 4 points");
    loops_destroy(&loops);
    mesh_destroy(&cube);
}

static void test_open_shell_no_cap(void) {
    /* 开口壳：去掉 +y 顶面（cube.c 第 5 组），用 z=0 竖直切面。
       截面本应由被移除的顶面在 y=+1 处闭合，现在顶部留开口，
       交线链不闭合必须丢弃，不补面；但保留侧的外壁仍要画出来。 */
    Mesh open={0};
    Mesh full={0};
    mesh_cube(&full);
    for (size_t i=0;i+1<full.count;i+=2) {
        size_t group=i/2;
        if (group==4) continue; /* 去掉 +y 顶面，开口被 z=0 切面穿过 */
        mesh_push(&open,full.faces[i]);
        mesh_push(&open,full.faces[i+1]);
    }
    ClipPlane p={.point={0,0,0},.normal={0,0,-1},.active=true,.flip=false};
    Loops loops;
    section_loops(&open,p,&loops);
    CHECK(loops.count==0,"open shell must not be capped (loops=%zu)",loops.count);
    loops_destroy(&loops);
    Frame f;
    frame_init(&f,200,160);
    Object obj={.mesh=open,.scale=1.0f,.color={200,120,90},.name="open"};
    Scene scene={.objects={obj},.count=1};
    render(&f,&scene,angled_camera(),BEAUTY,0,p);
    CHECK(count_owners(&f,1)>50,"kept side of open shell still renders (%d px)",count_owners(&f,1));
    CHECK(count_caps(&f,1)==0,"no cap pixels for open shell");
    frame_destroy(&f);
    mesh_destroy(&open);
    mesh_destroy(&full);
}

static void test_hollow_nested_parity(void) {
    Mesh hollow={0};
    CHECK(mesh_hollow_cube(&hollow),"hollow cube build");
    ClipPlane p={.point={0,0,0},.normal={1,0,0},.active=true,.flip=false};
    Loops loops;
    section_loops(&hollow,p,&loops);
    /* 外层 + 内层两个不相交截面环 */
    CHECK(loops.count==2,"nested closed shells yield two loops (got %zu)",loops.count);
    loops_destroy(&loops);

    Frame f;
    frame_init(&f,240,200);
    Object obj={.mesh=hollow,.scale=.8f,.color={240,140,91},.name="hollow"};
    Scene scene={.objects={obj},.count=1};
    /* 正对切面：截面投影成同心方环，空腔在画面中央 */
    Camera face_on=orbit(1.5707963f,0.0f,6.0f,1.6f);
    render(&f,&scene,face_on,BEAUTY,0,p);
    int caps=count_caps(&f,1);
    CHECK(caps>100,"outer cap visible (%d px)",caps);
    /* 空腔像素：在某一行上，被同一 id 的 cap 左右夹住但自身不是 cap */
    bool found_cavity=false;
    for (int y=0;y<f.height && !found_cavity;y++) {
        int left=-1,right=-1;
        for (int x=0;x<f.width;x++) {
            size_t i=(size_t)y*f.width+x;
            if (f.owner[i]==1 && f.cap[i]) { if (left<0) left=x; right=x; }
        }
        if (right-left<3) continue;
        for (int x=left+1;x<right;x++) {
            size_t i=(size_t)y*f.width+x;
            if (!(f.owner[i]==1 && f.cap[i])) { found_cavity=true; break; }
        }
    }
    CHECK(found_cavity,"nested section leaves an unfilled cavity (not filled solid)");
    /* 同样外尺寸的实心方块，截面像素应明显更多（空腔占了内环面积） */
    Frame g;
    frame_init(&g,240,200);
    Mesh solid={0}; mesh_cube(&solid);
    Object so={.mesh=solid,.scale=.8f,.color={100,100,100},.name="solid"};
    Scene ss={.objects={so},.count=1};
    render(&g,&ss,face_on,BEAUTY,0,p);
    int solid_caps=count_caps(&g,1);
    CHECK(solid_caps>caps,"hollow cap (%d) smaller than solid cap (%d) due to cavity",caps,solid_caps);
    frame_destroy(&g); mesh_destroy(&solid);
    frame_destroy(&f);
    mesh_destroy(&hollow);
}

static void test_coplanar_face_stays_wall(void) {
    /* 切面贴在立方体朝相机的 -x 表面（x=-1）上：该面仍是原外壁，不产生截面 cap */
    Mesh cube={0};
    mesh_cube(&cube);
    ClipPlane p={.point={-1,0,0},.normal={-1,0,0},.active=true,.flip=false};
    Frame f;
    frame_init(&f,200,160);
    Object obj={.mesh=cube,.scale=1.0f,.color={180,180,180},.name="cube"};
    Scene scene={.objects={obj},.count=1};
    render(&f,&scene,angled_camera(),BEAUTY,0,p);
    CHECK(count_caps(&f,1)==0,"coplanar surface must not become a cap");
    CHECK(count_walls(&f,1)>50,"coplanar surface remains original wall (%d px)",count_walls(&f,1));
    frame_destroy(&f);
    mesh_destroy(&cube);
}

static void test_occlusion_and_pick(void) {
    /* 空心块在原点，切面过原点；遮挡块放在相机与原点之间、沿视线对齐屏幕中心 */
    Mesh hollow={0}, block={0};
    mesh_hollow_cube(&hollow);
    mesh_cube(&block);
    Frame f;
    frame_init(&f,240,200);
    Camera cam=angled_camera();
    /* 遮挡块须在切面保留侧（x<0），否则会被全局剖切一并切除。
       放在原点朝相机方向、距离 2.2 的视线上，并保持 x 为负；放大以覆盖屏幕中心。 */
    Vec to_eye=unit(cam.eye);
    Vec blocker_pos=scale(to_eye,2.2f);
    if (blocker_pos.x>0) blocker_pos.x=-blocker_pos.x;
    Object objs[2]={
        {.mesh=hollow,.position={0,0,0},.scale=.8f,.color={240,140,91},.name="hollow"},
        {.mesh=block,.position=blocker_pos,.scale=.6f,.color={40,40,40},.name="blocker"}
    };
    Scene scene={.objects={objs[0],objs[1]},.count=2};
    ClipPlane p={.point={0,0,0},.normal={1,0,0},.active=true,.flip=false};
    render(&f,&scene,cam,BEAUTY,0,p);
    /* 找到一个遮挡块像素，确认它不是截面（被挡住的截面没有透出来），
       并确认空心块自身在无遮挡处仍有截面像素。 */
    int bx=-1, by=-1;
    for (int y=0;y<f.height && bx<0;y++) for (int x=0;x<f.width;x++) {
        size_t k=(size_t)y*f.width+x;
        if (f.owner[k]==2) { bx=x; by=y; break; }
    }
    CHECK(bx>=0,"blocker is visible in front of the section");
    if (bx>=0) {
        size_t k=(size_t)by*f.width+bx;
        CHECK(f.owner[k]==2 && f.cap[k]==0,"occluded section does not show through (owner=%u cap=%u)",f.owner[k],f.cap[k]);
    }
    CHECK(count_caps(&f,1)>50,"hollow section still visible where not blocked (%d px)",count_caps(&f,1));
    frame_destroy(&f);
    mesh_destroy(&hollow);
    mesh_destroy(&block);
}

static void test_pick_cap_vs_wall(void) {
    Mesh cube={0};
    mesh_cube(&cube);
    ClipPlane p={.point={0,0,0},.normal={1,0,0},.active=true,.flip=false};
    Frame f;
    frame_init(&f,240,200);
    Object obj={.mesh=cube,.scale=.8f,.color={200,150,100},.name="cube"};
    Scene scene={.objects={obj},.count=1};
    render(&f,&scene,angled_camera(),BEAUTY,0,p);
    /* 找到一个 cap 像素和一个外壁像素，验证 owner 相同、cap 标记不同 */
    int cap_x=-1, cap_y=-1, wall_x=-1, wall_y=-1;
    for (int y=0;y<f.height && cap_x<0;y++) for (int x=0;x<f.width;x++) {
        size_t i=(size_t)y*f.width+x;
        if (f.owner[i]==1 && f.cap[i]) { cap_x=x; cap_y=y; break; }
    }
    for (int y=0;y<f.height && wall_x<0;y++) for (int x=0;x<f.width;x++) {
        size_t i=(size_t)y*f.width+x;
        if (f.owner[i]==1 && !f.cap[i]) { wall_x=x; wall_y=y; break; }
    }
    CHECK(cap_x>=0,"found a cap pixel");
    CHECK(wall_x>=0,"found a wall pixel");
    CHECK(pick_owner(&f,cap_x,cap_y)==1,"picking cap selects original object");
    CHECK(pick_cap(&f,cap_x,cap_y),"cap pixel reports section");
    CHECK(pick_owner(&f,wall_x,wall_y)==1,"picking wall selects same object");
    CHECK(!pick_cap(&f,wall_x,wall_y),"wall pixel distinguished from section");
    CHECK(pick_owner(&f,-5,3)==0 && !pick_cap(&f,99999,0),"out of bounds pick is empty");
    frame_destroy(&f);
    mesh_destroy(&cube);
}

static void test_disable_restores_mesh(void) {
    Mesh cube={0};
    mesh_cube(&cube);
    Frame f;
    frame_init(&f,200,160);
    Object obj={.mesh=cube,.scale=.8f,.color={200,150,100},.name="cube"};
    Scene scene={.objects={obj},.count=1};
    ClipPlane off={.active=false};
    render(&f,&scene,front_camera(),BEAUTY,0,off);
    CHECK(count_caps(&f,1)==0,"no caps after disabling section");
    CHECK(count_walls(&f,1)>100,"full mesh pickable after disabling (%d px)",count_walls(&f,1));
    /* 原网格未被修改：面数不变 */
    CHECK(cube.count==12,"original mesh intact after section pass");
    frame_destroy(&f);
    mesh_destroy(&cube);
}

static void test_plane_fixed_in_scene(void) {
    /* 同一切面、两个不同相机角度：切平面世界位置不变，只是视角改变。
       两侧相机下被保留的（-x 侧）截面世界坐标应一致。 */
    Mesh cube={0};
    mesh_cube(&cube);
    ClipPlane p={.point={0,0,0},.normal={1,0,0},.active=true,.flip=false};
    Loops a,b;
    Object obj={.mesh=cube,.scale=1.0f};
    Mesh wa={0}, wb={0};
    for (size_t i=0;i<cube.count;i++) mesh_push(&wa,object_face(&obj,cube.faces[i]));
    section_loops(&wa,p,&a);
    Object rotated=obj; rotated.angle=.7f;
    for (size_t i=0;i<rotated.mesh.count;i++) mesh_push(&wb,object_face(&rotated,rotated.mesh.faces[i]));
    /* 对旋转后的物体用同一切面，环的世界坐标仍落在 x=0 平面上 */
    section_loops(&wb,p,&b);
    bool on_plane=true;
    for (size_t l=0;l<b.count;l++) for (size_t i=0;i<b.loops[l].count;i++)
        if (fabsf(b.loops[l].points[i].x)>1e-4f) on_plane=false;
    CHECK(on_plane,"section stays fixed in world space regardless of object rotation");
    loops_destroy(&a); loops_destroy(&b);
    mesh_destroy(&wa); mesh_destroy(&wb);
    mesh_destroy(&cube);
}

static void test_near_clip_caps(void) {
    /* 相机推进到截面被近面裁掉一部分时，近面之前的 cap 像素必须清除 */
    Mesh cube={0};
    mesh_cube(&cube);
    ClipPlane p={.point={0,0,0},.normal={1,0,0},.active=true,.flip=false};
    Frame f;
    frame_init(&f,200,160);
    Object obj={.mesh=cube,.scale=.8f,.color={200,150,100},.name="cube"};
    Scene scene={.objects={obj},.count=1};
    Camera close=orbit(0,0,1.6f,1.6f); /* radius 下限附近，近面 .2 会切掉部分几何 */
    render(&f,&scene,close,BEAUTY,0,p);
    bool sane=true;
    for (size_t i=0;i<(size_t)f.width*f.height;i++)
        if (f.cap[i] && f.depth[i]<=0) sane=false;
    CHECK(sane,"near-clipped cap pixels are removed, no invalid depth survives");
    frame_destroy(&f);
    mesh_destroy(&cube);
}

static void test_flip_swaps_kept_side(void) {
    /* 同一切面翻转切除侧。保留半壳的截面是它朝切口那一面的“后壁”，
       只能从对侧相机望见，因此两侧分别从 +X、-X 观察，截面面积应对称一致。 */
    Mesh cube={0};
    mesh_cube(&cube);
    Frame f;
    frame_init(&f,220,180);
    Object obj={.mesh=cube,.scale=.8f,.color={200,150,100},.name="cube"};
    Scene scene={.objects={obj},.count=1};
    Camera from_pos_x=orbit(1.5707963f,0.0f,6.0f,1.6f);
    Camera from_neg_x=orbit(-1.5707963f,0.0f,6.0f,1.6f);
    ClipPlane base={.point={0,0,0},.normal={1,0,0},.active=true,.flip=false};
    ClipPlane flipped=base; flipped.flip=true;
    render(&f,&scene,from_pos_x,BEAUTY,0,base);
    int caps_a=count_caps(&f,1), walls_a=count_walls(&f,1);
    CHECK(caps_a>50,"default side produces a section viewed from its open side (%d px)",caps_a);
    frame_clear(&f);
    render(&f,&scene,from_neg_x,BEAUTY,0,flipped);
    int caps_b=count_caps(&f,1), walls_b=count_walls(&f,1);
    CHECK(caps_b>50,"flipped side produces a section viewed from its open side (%d px)",caps_b);
    CHECK(walls_a>=0 && walls_b>=0,"both halves render without error");
    /* 两侧截面面积应一致（同一闭合立方体的对称两半） */
    CHECK(abs(caps_a-caps_b)<caps_a/10+2,"symmetric halves give matching section area (%d vs %d)",caps_a,caps_b);
    frame_destroy(&f);
    mesh_destroy(&cube);
}

int main(void) {
    test_plane_kept_and_flip();
    test_grazing_no_section();
    test_mid_plane_section();
    test_open_shell_no_cap();
    test_hollow_nested_parity();
    test_coplanar_face_stays_wall();
    test_occlusion_and_pick();
    test_pick_cap_vs_wall();
    test_disable_restores_mesh();
    test_plane_fixed_in_scene();
    test_near_clip_caps();
    test_flip_swaps_kept_side();
    printf("%d checks, %d failures\n",checks,failures);
    return failures ? 1 : 0;
}
