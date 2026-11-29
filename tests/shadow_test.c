#include "foundry.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static int failures=0;

#define CHECK(cond,message) do { \
    if (cond) printf("  ok  %s\n",message); \
    else { printf(" FAIL  %s\n",message); failures++; } \
} while (0)

static Scene scene;
static ShadowAccel accel;
static Frame frame;

static void setup_scene(const char *obj_path) {
    shadow_accel_destroy(&accel);
    scene_destroy(&scene);
    if (!sample_scene(&scene)) { fprintf(stderr,"sample scene failed\n"); exit(1); }
    if (obj_path && !scene_add_obj(&scene,obj_path)) { fprintf(stderr,"import failed\n"); exit(1); }
    if (!shadow_accel_build(&accel,&scene)) { fprintf(stderr,"accel build failed\n"); exit(1); }
}

static float brightness(size_t index) {
    return (frame.rgb[3*index]+frame.rgb[3*index+1]+frame.rgb[3*index+2])/3.f;
}

/* 统计底座（owner 4）上落在给定世界 x/z 窗口内像素的平均亮度 */
static float region_average(float xmin,float xmax,float zmin,float zmax) {
    double sum=0; int count=0;
    for (size_t i=0;i<(size_t)frame.width*frame.height;i++) {
        if (frame.owner[i]!=4) continue;
        Vec w=frame.world[i];
        if (w.x>=xmin && w.x<=xmax && w.z>=zmin && w.z<=zmax) { sum+=brightness(i); count++; }
    }
    return count ? (float)(sum/count) : -1;
}

/* ---------- 世界空间的阴影光线规则 ---------- */
static void test_ray_rules(void) {
    setup_scene(NULL);
    Vec up={0,1,0}, down={0,-1,0}, east={1,0,0}, west={-1,0,0};
    /* 地板表面上的点向下看：自己的两张面都不会在这个点挡光 */
    Vec floor_point={0,0,0};
    CHECK(!shadow_blocked(&accel,floor_point,down,3,0),"接收面自身不在该点挡光");
    CHECK(!shadow_blocked(&accel,floor_point,down,3,1),"同物体另一张共面地板面也不在此点挡光");
    /* 立方体正下方朝上看被挡住，与面朝向无关 */
    CHECK(shadow_blocked(&accel,(Vec){-1,0,0},up,3,0),"面从两侧都可挡光（立方体正下方）");
    /* 沿地板平面擦过不算 */
    CHECK(!shadow_blocked(&accel,(Vec){0,0,4.5f},east,3,0),"沿面擦过不算遮挡");
    /* 立方体 +x 面（局部面 7）内点：朝内被对面的凸起面挡；朝外的射线只在负距离处遇面 */
    Triangle side_face=object_face(&scene.objects[0],scene.objects[0].mesh.faces[7]);
    Vec side_point=scale(add(side_face.v[0],side_face.v[2]),.5f);
    side_point=add(side_point,scale(subtract(side_face.v[1],side_point),.25f));
    CHECK(shadow_blocked(&accel,side_point,west,1,7),"同一物件凸起的另一面能挡光");
    /* 用八面体（id=2）的孤立表面点验证朝外光线不被接收面自身挡 */
    Triangle oct_face=object_face(&scene.objects[1],scene.objects[1].mesh.faces[0]);
    Vec oct_point=scale(add(oct_face.v[0],add(oct_face.v[1],oct_face.v[2])),1.f/3.f);
    Vec outward=unit(subtract(oct_point,scene.objects[1].position));
    CHECK(!shadow_blocked(&accel,oct_point,outward,2,0),"朝外的光线不被接收面自身挡");
    /* 穿过挡光面边缘也算 */
    CHECK(shadow_blocked(&accel,(Vec){-1+0.85f,0,0},up,3,0),"穿过挡光面边缘也算遮挡");
}

/* ---------- OBJ 材质解析 ---------- */
static void test_obj_material(const char *path) {
    setup_scene(path);
    const Mesh *mesh=&scene.objects[3].mesh;
    int open=0, closed=0;
    for (size_t i=0;i<mesh->count;i++) { open+=mesh->open[i]; closed+=!mesh->open[i]; }
    CHECK(open==2 && closed==4,"shadow_open 之后的面透光，其余材质和未指定材质的面挡光");
    int accel_open=0;
    for (size_t i=0;i<accel.primitive_count;i++)
        if (accel.primitives[i].owner==4) accel_open+=accel.primitives[i].open;
    CHECK(accel_open==2,"加速结构保留逐面透光标志");
}

/* ---------- 端到端管线：投影位置、材质对调、相机无关、渲染模式 ---------- */
static void test_pipeline(const char *obj_a,const char *obj_b) {
    Vec light=light_direction(-0.463648f,1.107149f);
    Camera camera=orbit(.37f,.33f,5.8f,1.6f);
    frame_destroy(&frame);
    if (!frame_init(&frame,760,480)) exit(1);

    /* 两块投影质心周围的小世界窗口（实测阴影质心 A: x≈+.30 / B: x≈−.14, z≈1.28）*/
    const float zmin=1.18f, zmax=1.38f;
    const float right_xmin=0.22f, right_xmax=0.38f;
    const float left_xmin=-0.22f, left_xmax=-0.06f;

    setup_scene(obj_a);
    render(&frame,&scene,&accel,camera,BEAUTY,0,true,light);
    float a_right=region_average(right_xmin,right_xmax,zmin,zmax);
    float a_left=region_average(left_xmin,left_xmax,zmin,zmax);
    CHECK(a_right>=0 && a_left>=0,"两块投影区域都能在底座上采样到");
    CHECK(a_right<75 && a_left>120,"A：右区被遮光片压到底光，左区透过 shadow_open 保持直射");

    setup_scene(obj_b);
    render(&frame,&scene,&accel,camera,BEAUTY,0,true,light);
    float b_right=region_average(right_xmin,right_xmax,zmin,zmax);
    float b_left=region_average(left_xmin,left_xmax,zmin,zmax);
    CHECK(b_left<75 && b_right>120,"B：互换材质后左区变暗、右区变亮（明暗对调）");
    CHECK(b_right>a_right+40.f && a_left>b_left+40.f,"对调幅度为直射/底光级差");

    /* 相机换角度拉近：同一世界窗口仍是底光级别 */
    Camera other=orbit(-1.1f,.7f,4.2f,1.6f);
    render(&frame,&scene,&accel,other,BEAUTY,0,true,light);
    float moved_left=region_average(left_xmin,left_xmax,zmin,zmax);
    CHECK(moved_left>=0 && moved_left<75,"相机转动/拉近后影子仍落在相同模型位置（挡板可离屏）");

    /* 关闭检查后该区域恢复直射 */
    render(&frame,&scene,&accel,camera,BEAUTY,0,false,light);
    float off_left=region_average(left_xmin,left_xmax,zmin,zmax);
    CHECK(off_left>120,"关闭投影检查后恢复全光照");

    /* Depth / Normals 照常显示可见表面，且仍有归属可点选 */
    size_t probe=0;
    for (size_t i=0;i<(size_t)frame.width*frame.height;i++)
        if (frame.owner[i]==4) { probe=i; break; }
    render(&frame,&scene,&accel,camera,NORMAL,0,true,light);
    bool normal_ok=frame.owner[probe]!=0;
    render(&frame,&scene,&accel,camera,DEPTH,0,true,light);
    bool depth_ok=frame.owner[probe]!=0 && frame.depth[probe]>0;
    CHECK(normal_ok && depth_ok,"Depth 和 Normals 照常显示可见表面");

    /* 相机贴近触发近裁剪：可见底座像素的世界位置仍落在底座平面与边界内，且不产生自阴影 */
    Camera close=orbit(.37f,.33f,1.6f,1.6f);
    render(&frame,&scene,&accel,close,BEAUTY,0,true,light);
    int bad=0, spurious=0, floor_px=0;
    Vec down={0,-1,0};
    for (size_t i=0;i<(size_t)frame.width*frame.height;i++) {
        if (frame.owner[i]!=3) continue;
        floor_px++;
        Vec w=frame.world[i];
        if (!isfinite(w.x)||!isfinite(w.y)||!isfinite(w.z)) bad++;
        if (fabsf(w.y)>.05f || w.x<-6.01f || w.x>6.01f || w.z<-5.01f || w.z>5.01f) bad++;
        if (shadow_blocked(&accel,w,down,3,frame.face[i])) spurious++;
    }
    CHECK(floor_px>0 && bad==0,"近裁剪后世界位置仍是真实表面点");
    CHECK(spurious==0,"近裁剪区域不产生接收面自身的伪阴影");
}

/* ---------- 转动光源：直射随方向变化，阴影保留底光 ---------- */
static void test_light_rotation(void) {
    setup_scene(NULL);
    Camera camera=orbit(.37f,.33f,5.8f,1.6f);
    frame_destroy(&frame);
    if (!frame_init(&frame,760,480)) exit(1);
    Vec l1=light_direction(-0.463648f,1.107149f);
    Vec l2=light_direction(1.9f,.25f);

    /* 无遮挡地板点：两个方向下亮度应明显变化 */
    size_t lit_pixel=0;
    render(&frame,&scene,&accel,camera,BEAUTY,0,true,l1);
    for (size_t i=0;i<(size_t)frame.width*frame.height;i++)
        if (frame.owner[i]==3 && brightness(i)>60) { lit_pixel=i; break; }
    float first=brightness(lit_pixel);
    render(&frame,&scene,&accel,camera,BEAUTY,0,true,l2);
    float second=brightness(lit_pixel);
    CHECK(fabsf(second-first)>.5f,"无遮挡处按新方向更新直射亮度");

    /* 选取在两个来光方向下都处于遮挡中的可见底座像素，其亮度应保持同一底光级别 */
    render(&frame,&scene,&accel,camera,BEAUTY,0,true,l1);
    size_t stable_pixel=0;
    for (size_t i=0;i<(size_t)frame.width*frame.height;i++) {
        if (frame.owner[i]!=3) continue;
        Vec p=frame.world[i];
        if (shadow_blocked(&accel,p,l1,3,frame.face[i]) && shadow_blocked(&accel,p,l2,3,frame.face[i])) {
            stable_pixel=i; break;
        }
    }
    CHECK(stable_pixel!=0,"存在底光级别的阴影像素");
    if (stable_pixel) {
        float s1=brightness(stable_pixel);
        Vec stable_world=frame.world[stable_pixel];
        render(&frame,&scene,&accel,camera,BEAUTY,0,true,l2);
        float s2=-1, nearest=1e9f;
        for (size_t i=0;i<(size_t)frame.width*frame.height;i++) {
            if (frame.owner[i]!=3) continue;
            Vec delta=subtract(frame.world[i],stable_world);
            float d2=dot(delta,delta);
            if (d2<nearest) { nearest=d2; s2=brightness(i); }
        }
        CHECK(nearest<.02f && fabsf(s2-s1)<2.f,"遮住的地方保留原有底光");
    }
}

int main(int argc,char **argv) {
    if (argc<3) { fprintf(stderr,"usage: %s board_a.obj board_b.obj\n",argv[0]); return 2; }
    printf("ray rules:\n");      test_ray_rules();
    printf("obj material:\n");   test_obj_material(argv[1]);
    printf("pipeline:\n");       test_pipeline(argv[1],argv[2]);
    printf("light rotation:\n"); test_light_rotation();
    frame_destroy(&frame);
    shadow_accel_destroy(&accel);
    scene_destroy(&scene);
    printf(failures ? "\n%d FAILURE(S)\n" : "\nall passed\n",failures);
    return failures ? 1 : 0;
}
