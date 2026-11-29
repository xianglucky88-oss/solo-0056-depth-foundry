/* 核心几何/配准/校样的主机侧检查（gcc 直接编译，不参与 macOS app 构建） */
#include "foundry.h"
#include "eigen.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures=0;
#define CHECK(cond,...) do { if (!(cond)) { printf("FAIL %s:%d ",__FILE__,__LINE__); printf(__VA_ARGS__); printf("\n"); failures++; } } while (0)

static float frand(unsigned *seed) {
    *seed=*seed*1103515245u+12345u;
    return (float)((*seed>>8)&0xffff)/65535.0f-.5f;
}

static Rigid random_rigid(unsigned *seed) {
    float ax=frand(seed)*3, ay=frand(seed)*3, az=frand(seed)*3;
    float cx=cosf(ax),sx=sinf(ax),cy=cosf(ay),sy=sinf(ay),cz=cosf(az),sz=sinf(az);
    float rx[3][3]={{1,0,0},{0,cx,-sx},{0,sx,cx}};
    float ry[3][3]={{cy,0,sy},{0,1,0},{-sy,0,cy}};
    float rz[3][3]={{cz,-sz,0},{sz,cz,0},{0,0,1}};
    Rigid r={0};
    for (int i=0;i<3;i++) for (int j=0;j<3;j++) {
        float tmp[3];
        for (int k=0;k<3;k++) tmp[k]=ry[i][0]*rz[0][j]+ry[i][1]*rz[1][j]+ry[i][2]*rz[2][j];
        (void)tmp;
        r.m[i][j]=rx[i][0]*(ry[0][0]*rz[0][j]+ry[0][1]*rz[1][j]+ry[0][2]*rz[2][j])
                 +rx[i][1]*(ry[1][0]*rz[0][j]+ry[1][1]*rz[1][j]+ry[1][2]*rz[2][j])
                 +rx[i][2]*(ry[2][0]*rz[0][j]+ry[2][1]*rz[1][j]+ry[2][2]*rz[2][j]);
    }
    r.t=(Vec){frand(seed)*4,frand(seed)*4,frand(seed)*4};
    return r;
}

static bool cube_mesh(Mesh *mesh,float half) {
    Vec corners[8];
    int n=0;
    for (int i=0;i<8;i++) corners[n++]=(Vec){(i&1?half:-half),(i&2?half:-half),(i&4?half:-half)};
    static const int faces[12][3]={{0,1,3},{0,3,2},{4,6,7},{4,7,5},{0,4,5},{0,5,1},
        {2,3,7},{2,7,6},{1,5,7},{1,7,3},{0,2,6},{0,6,4}};
    for (int i=0;i<12;i++) {
        Triangle t={{corners[faces[i][0]],corners[faces[i][1]],corners[faces[i][2]]}};
        if (!mesh_push(mesh,t)) return false;
    }
    return true;
}

static void test_align_random(void) {
    unsigned seed=99;
    for (int trial=0;trial<40;trial++) {
        Rigid truth=random_rigid(&seed);
        AnchorPair pairs[6];
        Vec raw[6]={{1,2,3},{4,-1,2},{-3,2.5f,-4},{2.2f,3.7f,-1.1f},{-4,-4,.5f},{3.1f,-2.8f,4.4f}};
        for (int i=0;i<6;i++) {
            Rigid inverse=rigid_inverse(&truth);
            pairs[i].base=raw[i];
            pairs[i].revised=rigid_apply(&inverse,raw[i]);
            pairs[i].have_base=pairs[i].have_revised=true;
        }
        AlignResult result=rigid_align(pairs,6,1e-4f);
        if (result.status!=ALIGN_OK) { CHECK(0,"trial %d status %d",trial,result.status); continue; }
        for (int i=0;i<6;i++) {
            Vec mapped=rigid_apply(&result.rigid,pairs[i].revised);
            float d=sqrtf(dot(subtract(mapped,pairs[i].base),subtract(mapped,pairs[i].base)));
            CHECK(d<1e-4f,"trial %d pair %d residual %.6f",trial,i,d);
        }
        /* 必须是纯转动（正交、行列式 +1） */
        float det=0;
        for (int k=0;k<3;k++) {
            int rows[2],ri=0;
            for (int i=0;i<3;i++) if (i!=k) rows[ri++]=i;
            float cof=result.rigid.m[rows[0]][1]*result.rigid.m[rows[1]][2]
                     -result.rigid.m[rows[0]][2]*result.rigid.m[rows[1]][1];
            det+=(k%2?-1:1)*result.rigid.m[k][0]*cof;
        }
        CHECK(fabsf(det-1)<1e-5f,"trial %d det %.6f",trial,det);
    }
}

static void test_reject_rules(void) {
    AnchorPair pairs[4];
    /* 不足三对 */
    pairs[0]=(AnchorPair){{0,0,0},{0,0,0},true,true};
    pairs[1]=(AnchorPair){{1,0,0},{1,0,0},true,true};
    CHECK(rigid_align(pairs,2,1).status==ALIGN_TOO_FEW,"too few");
    /* 共线 */
    for (int i=0;i<4;i++) {
        float t=i*1.3f;
        pairs[i]=(AnchorPair){{t,0,0},{t,0,0},true,true};
    }
    CHECK(rigid_align(pairs,4,1).status==ALIGN_BASE_COLLINEAR,"base collinear");
    /* 改版共线（基准不共线） */
    Vec base[4]={{0,0,0},{1,0,0},{0,1,0},{1,1,1}};
    for (int i=0;i<4;i++) pairs[i]=(AnchorPair){base[i],{i*1.3f,0,0},true,true};
    CHECK(rigid_align(pairs,4,1).status==ALIGN_REVISED_COLLINEAR,"revised collinear");
    /* 容差超限 */
    AnchorPair noisy[3]={
        {{0,0,0},{0,0,0},true,true},
        {{5,0,0},{5.5f,0,0},true,true},
        {{0,5,0},{0,5,0},true,true}
    };
    AlignResult r=rigid_align(noisy,3,.1f);
    CHECK(r.status==ALIGN_OVER_TOLERANCE,"over tolerance got %d",r.status);
    CHECK(r.over_distance>0.1f && r.over_pair==1,"over distance %.3f pair %zu",r.over_distance,r.over_pair);
    /* 恰好三对非共线：解唯一且通过 */
    AnchorPair tri[3]={
        {{0,0,0},{0,0,0},true,true},
        {{5,0,0},{5,0,0},true,true},
        {{0,5,0},{0,5,0},true,true}
    };
    CHECK(rigid_align(tri,3,.01f).status==ALIGN_OK,"three non-collinear");
    /* 4 点共面（含镜像歧义）：Horn 的反射/退化检测应拒绝，不能给出镜像解 */
    AnchorPair planar[4]={
        {{0,0,0},{0,0,0},true,true},
        {{5,0,0},{5,0,0},true,true},
        {{0,5,0},{0,5,0},true,true},
        {{5,5,0},{-5,5,0},true,true} /* 第四点镜像，破坏刚体一致性 */
    };
    AlignStatus planar_status=rigid_align(planar,4,1).status;
    CHECK(planar_status==ALIGN_NOT_UNIQUE || planar_status==ALIGN_OVER_TOLERANCE,
          "planar/mirror must reject, got %d",planar_status);
    /* 容差边界：残差恰好等于容差应通过（<=），略超则拒绝 */
    AnchorPair edge_case[3]={
        {{0,0,0},{0,0,0},true,true},
        {{5,0,0},{5.1f,0,0},true,true},
        {{0,5,0},{0,5,0},true,true}
    };
    CHECK(rigid_align(edge_case,3,.1f).status==ALIGN_OK,"at tolerance accepted");
    CHECK(rigid_align(edge_case,3,.05f).status==ALIGN_OVER_TOLERANCE,"over tolerance rejected");
}

static void test_confirm_keeps_previous(void) {
    Compare compare={0};
    compare.locate_tolerance=1;
    compare.fit_span=10;
    /* 先建立一个生效对齐 */
    unsigned seed=7;
    Rigid truth=random_rigid(&seed);
    Rigid truth_inv=rigid_inverse(&truth);
    Vec raw[4]={{1,1,1},{3,-2,1},{-2,2,-3},{2,3,-1}};
    for (int i=0;i<4;i++) {
        compare.pairs[i].base=raw[i];
        compare.pairs[i].revised=rigid_apply(&truth_inv,raw[i]);
        compare.pairs[i].have_base=compare.pairs[i].have_revised=true;
    }
    compare.pair_count=4;
    CHECK(compare_confirm(&compare)==ALIGN_OK,"first confirm");
    CHECK(compare.aligned,"aligned flag");
    Rigid kept=compare.rigid;
    /* 再用共线点确认，必须失败且保留旧变换 */
    for (int i=0;i<4;i++) compare.pairs[i]=(AnchorPair){{i,0,0},{i,0,0},true,true};
    CHECK(compare_confirm(&compare)==ALIGN_BASE_COLLINEAR,"second confirm rejected");
    for (int i=0;i<3;i++) for (int j=0;j<3;j++)
        CHECK(compare.rigid.m[i][j]==kept.m[i][j],"rigid preserved m%d%d",i,j);
}

static void test_pick_and_proof(void) {
    Mesh base={0}, revised={0};
    CHECK(cube_mesh(&base,2),"cube base");
    CHECK(cube_mesh(&revised,2),"cube revised");
    Compare compare={0};
    compare.base_mesh=base; compare.revised_mesh=revised;
    compare.rigid=rigid_identity();
    compare.depth_tolerance=.05f;
    compare.base_target=(Vec){0}; compare.revised_target=(Vec){0};
    compare.orbit_radius=8;
    /* 沿 -Z 方向的正面正交取景 */
    /* 相机在 +Z 朝 -Z；立方体前表面 z=-2，视空间深度 10（eye.z=8） */
    Camera camera=ortho_camera((Vec){0},0,0,8,1);
    CHECK(fabsf(camera.forward.z+1)<1e-5f,"camera forward");
    RayHit hit=ortho_pick(&base,NULL,camera,0,0,1);
    CHECK(hit.hit && fabsf(hit.point.z+2)<1e-5f,"front face pick z=%.4f",hit.hit?hit.point.z:-99);
    /* 改版整体沿视线朝相机挪两单位：t.z=+2，前表面深度由 10 变为 8 */
    compare.rigid.t=(Vec){0,0,2};
    Proof proof;
    CHECK(proof_init(&proof,120,120),"proof init");
    proof_render(&proof,&compare,camera);
    float bz,rz,delta;
    ProofClass kind=proof_classify(&proof,60,60,&bz,&rz,&delta);
    CHECK(kind==PROOF_NEAR,"moved boss should read NEAR, got %d",kind);
    CHECK(fabsf(bz-10)<1e-4f && fabsf(rz-8)<1e-4f,"depths %.3f %.3f",bz,rz);
    CHECK(fabsf(delta+2)<1e-4f,"delta should be -2, got %.3f",delta);
    /* 两版重合：一致 */
    compare.rigid=rigid_identity();
    proof_render(&proof,&compare,camera);
    CHECK(proof_classify(&proof,60,60,&bz,&rz,&delta)==PROOF_MATCH,"identical reads MATCH");
    CHECK(fabsf(delta)<1e-5f,"delta zero %.4f",delta);
    /* 背景像素：两版都空，保留背景 */
    CHECK(proof_classify(&proof,2,2,NULL,NULL,NULL)==PROOF_BACKGROUND,"background kept");
    /* 改版放大到 3 半边长：超出基准轮廓处只露出改版（添料） */
    mesh_destroy(&revised);
    CHECK(cube_mesh(&revised,3),"bigger cube");
    compare.revised_mesh=revised;
    proof_render(&proof,&compare,camera);
    /* 大立方体半宽 3 覆盖 x∈[37.5,82.5]，基准半宽 2 覆盖 [45,75]，x=40 只在改版内（添料） */
    ProofClass edge=proof_classify(&proof,40,60,NULL,NULL,NULL);
    CHECK(edge==PROOF_REVISED_ONLY,"added material outside base got %d",edge);
    /* 基准独有的区域：缩小改版后只露基准（缺料） */
    mesh_destroy(&revised);
    CHECK(cube_mesh(&revised,1),"smaller cube");
    compare.revised_mesh=revised;
    proof_render(&proof,&compare,camera);
    /* 小立方体半宽 1 覆盖 [52.5,67.5]，x=70 只在基准内 */
    CHECK(proof_classify(&proof,70,60,NULL,NULL,NULL)==PROOF_BASE_ONLY,"missing material got class");
    proof_destroy(&proof);
    mesh_destroy(&base); mesh_destroy(&revised);
}

static void write_box(FILE *f,const Vec corners[8],int vertex_offset) {
    /* 与 cube_mesh 相同的 0 基面表；写入前按几何中心校正为外向绕序 */
    static const int fc[12][3]={{0,2,3},{0,3,1},{4,7,6},{4,5,7},{0,6,7},{0,7,4},
        {2,6,7},{2,7,3},{1,3,7},{1,7,5},{0,4,6},{0,6,2}};
    for (int i=0;i<8;i++) fprintf(f,"v %g %g %g\n",corners[i].x,corners[i].y,corners[i].z);
    Vec center={0};
    for (int i=0;i<8;i++) center=add(center,corners[i]);
    center=scale(center,1.0f/8);
    for (int i=0;i<12;i++) {
        Vec a=corners[fc[i][0]], b=corners[fc[i][1]], c=corners[fc[i][2]];
        Vec normal=cross(subtract(b,a),subtract(c,a));
        Vec outward=subtract(scale(add(a,add(b,c)),1.0f/3),center);
        int flip=dot(normal,outward)<0;
        int ia=fc[i][0], ib=flip?fc[i][2]:fc[i][1], ic=flip?fc[i][1]:fc[i][2];
        fprintf(f,"f %d %d %d\n",vertex_offset+ia+1,vertex_offset+ib+1,vertex_offset+ic+1);
    }
}
static void test_obj_pipeline(void) {
    const char *dir="/tmp/foundry-test-data";
    char base_path[256], rev_path[256];
    snprintf(base_path,sizeof(base_path),"%s/base.obj",dir);
    snprintf(rev_path,sizeof(rev_path),"%s/revised.obj",dir);
    /* 基准：边长 4 的立方体（z∈[-2,2]）+ 立于顶面的凸台 z∈[2,4] */
    FILE *f=fopen(base_path,"w");
    CHECK(f!=NULL,"open base obj");
    if (f) {
        fprintf(f,"# base\n");
        Vec box[8];
        for (int i=0;i<8;i++) box[i]=(Vec){(i&1?2.f:-2.f),(i&2?2.f:-2.f),(i&4?2.f:-2.f)};
        write_box(f,box,0);
        Vec boss[8]={{-.5f,-.5f,2},{.5f,-.5f,2},{.5f,.5f,2},{-.5f,.5f,2},
                     {-.5f,-.5f,4},{.5f,-.5f,4},{.5f,.5f,4},{-.5f,.5f,4}};
        write_box(f,boss,8);
        fclose(f);
    }
    /* 改版导出时整体平移 place（转动由随机配准测试覆盖）。
       未改动的立方体随整体平移；凸台额外沿 +Z（相机方向）挪 2。
       rev 文件坐标 = inv(place)(世界坐标)。 */
    f=fopen(rev_path,"w");
    CHECK(f!=NULL,"open revised obj");
    if (f) {
        Rigid place={.m={{1,0,0},{0,1,0},{0,0,1}},.t={10,-4,7}};
        Rigid export_xform=rigid_inverse(&place);
        Vec box[8];
        for (int i=0;i<8;i++) box[i]=(Vec){(i&1?2.f:-2.f),(i&2?2.f:-2.f),(i&4?2.f:-2.f)};
        Vec boss_world[8]={{-.5f,-.5f,2},{.5f,-.5f,2},{.5f,.5f,2},{-.5f,.5f,2},
                           {-.5f,-.5f,6},{.5f,-.5f,6},{.5f,.5f,6},{-.5f,.5f,6}};
        Vec moved_box[8], moved_boss[8];
        for (int i=0;i<8;i++) moved_box[i]=rigid_apply(&export_xform,box[i]);
        for (int i=0;i<8;i++) moved_boss[i]=rigid_apply(&export_xform,boss_world[i]);
        write_box(f,moved_box,0);
        write_box(f,moved_boss,8);
        fclose(f);
    }
    Compare *compare=compare_open(base_path,rev_path);
    CHECK(compare!=NULL,"compare open");
    if (compare) {
        CHECK(compare->pair_count==0 && !compare->aligned,"fresh state");
        /* 4 个非共面角点；纯平移下 rev 锚点 = base - t */
        Vec box_local[4]={{-2,-2,-2},{2,-2,-2},{-2,2,-2},{-2,-2,2}};
        Rigid place={.m={{1,0,0},{0,1,0},{0,0,1}},.t={10,-4,7}};
        Rigid inverse=rigid_inverse(&place);
        for (int i=0;i<4;i++) {
            compare->pairs[compare->pair_count].base=box_local[i];
            compare->pairs[compare->pair_count].revised=rigid_apply(&inverse,box_local[i]);
            compare->pairs[compare->pair_count].have_base=true;
            compare->pairs[compare->pair_count].have_revised=true;
            compare->pair_count++;
        }
        AlignStatus st=compare_confirm(compare);
        CHECK(st==ALIGN_OK,"obj align status %d",st);
        if (st==ALIGN_OK) {
            for (int i=0;i<3;i++) for (int j=0;j<3;j++)
                CHECK(fabsf(compare->rigid.m[i][j]-place.m[i][j])<1e-4f,"recovered rotation %d%d",i,j);
            CHECK(fabsf(compare->rigid.t.x-place.t.x)<1e-4f
               && fabsf(compare->rigid.t.y-place.t.y)<1e-4f
               && fabsf(compare->rigid.t.z-place.t.z)<1e-4f,"recovered translation");
            /* 校样：相机在 +Z 朝 -Z，凸台在两版都可见处，改版顶面世界 z=6 vs 基准 z=4 */
            Camera camera=ortho_camera(compare->base_target,0,0,compare->orbit_radius,1);
            Proof proof;
            CHECK(proof_init(&proof,200,200),"proof 2");
            proof_render(&proof,compare,camera);
            int near_count=0, sample_x=-1, sample_y=-1;
            for (int y=0;y<200 && sample_x<0;y++) for (int x=0;x<200;x++)
                if (proof.class_id[y*200+x]==PROOF_NEAR) { near_count++; sample_x=x; sample_y=y; }
            CHECK(near_count>0,"expected NEAR pixels on the moved boss, got none");
            if (sample_x>=0) {
                float bz,rz,delta;
                proof_classify(&proof,sample_x,sample_y,&bz,&rz,&delta);
                CHECK(fabsf(delta+2)<.01f,"boss delta -2 got %.3f (bz %.3f rz %.3f)",delta,bz,rz);
            }
            proof_destroy(&proof);
        }
        compare_close(compare);
    }
}

static void test_anchor_persistence(void) {
    Mesh base={0}, revised={0};
    CHECK(cube_mesh(&base,2),"cube a");
    CHECK(cube_mesh(&revised,2),"cube b");
    Compare compare={0};
    compare.base_mesh=base; compare.revised_mesh=revised;
    compare.rigid=rigid_identity();
    compare.base_target=compare.revised_target=(Vec){0};
    compare.orbit_radius=8;
    compare.base_yaw=compare.revised_yaw=0;
    compare.base_pitch=compare.revised_pitch=0;
    compare.base_zoom=compare.revised_zoom=1;
    compare.depth_tolerance=.05f;
    /* 在正面中心拾取一个基准锚点（文件坐标），它必须落在 z=-2 的前表面 */
    RayHit hit=compare_pick(&compare,0,60,60,120,120);
    CHECK(hit.hit,"anchor pick hits");
    CHECK(fabsf(hit.point.z+2)<1e-4f,"anchor on front face z=%.3f",hit.point.z);
    compare.pairs[0].base=hit.point; compare.pairs[0].have_base=true;
    compare.pairs[0].revised=hit.point; compare.pairs[0].have_revised=true;
    compare.pair_count=1;
    /* 转动取景后重新渲染，marker 仍由同一文件坐标投影，位置随相机正确更新 */
    Frame f1={0}, f2={0};
    CHECK(frame_init(&f1,120,120) && frame_init(&f2,120,120),"frames");
    compare_render_calib(&compare,&f1,&f2);
    compare.base_yaw=1.1f; compare.revised_yaw=-.7f; compare.base_pitch=.4f;
    compare_render_calib(&compare,&f1,&f2);
    /* marker 像素附近应仍有归属（表面在新取景下可见或被遮挡都不应崩溃/越界） */
    CHECK(pick_owner(&f1,60,60)>=0 && pick_owner(&f2,60,60)>=0,"owner valid after orbit");
    /* 删对后计数归零，且渲染仍正常 */
    CHECK(compare_pop_pair(&compare),"pop pair");
    CHECK(compare.pair_count==0 && compare_complete_pairs(&compare)==0,"pair removed");
    compare_render_calib(&compare,&f1,&f2);
    frame_destroy(&f1); frame_destroy(&f2);
    mesh_destroy(&base); mesh_destroy(&revised);
}

static void test_angled_pick_consistency(void) {
    Mesh mesh={0};
    CHECK(cube_mesh(&mesh,2),"angled cube");
    /* 多个斜视角下，像素中心射线击中的点必须落在某个三角面内，且沿视线深度非负、通过近裁 */
    float yaws[]={.3f,.9f,-.7f,1.4f};
    float pitches[]={.2f,-.5f,.8f,-.3f};
    for (int t=0;t<4;t++) {
        Camera camera=ortho_camera((Vec){0},yaws[t],pitches[t],8,1);
        /* 逐像素拾取，命中点都应满足 t>=near */
        int hits=0;
        for (int y=0;y<100;y+=5) for (int x=0;x<100;x+=5) {
            float ndc_x=((float)x+.5f)/100*2-1;
            float ndc_y=1-((float)y+.5f)/100*2;
            RayHit hit=ortho_pick(&mesh,NULL,camera,ndc_x,ndc_y,1);
            if (hit.hit) {
                CHECK(hit.along>=camera.near,"angled hit respects near plane");
                /* 命中点反投影应回到同一像素附近 */
                Vec view=camera_space(camera,hit.point);
                float hh=camera.fit_radius, hw=hh;
                float sx=50+(view.x/hw)*50, sy=50-(view.y/hh)*50;
                CHECK(fabsf(sx-x)<=1.5f && fabsf(sy-y)<=1.5f,
                      "pick reprojection drifts (%.2f,%.2f) vs pixel (%d,%d)",sx,sy,x,y);
                hits++;
            }
        }
        CHECK(hits>20,"angled view should hit many pixels, got %d",hits);
    }
    mesh_destroy(&mesh);
}

static void test_known_rotation_direction(void) {
    /* 已知 Rz(90°)：配准恢复的矩阵必须方向正确，且 R*(1,0,0)=(0,1,0) */
    float angle=3.14159265f/2, c=cosf(angle), s=sinf(angle);
    Rigid rz={.m={{c,-s,0},{s,c,0},{0,0,1}}};
    Rigid inv=rigid_inverse(&rz);
    Vec base[5]={{1,0,0},{0,1,0},{0,0,1},{1,1,1},{-1,2,-1}};
    AnchorPair pairs[5];
    for (int i=0;i<5;i++) {
        pairs[i].base=base[i];
        pairs[i].revised=rigid_apply(&inv,base[i]);
        pairs[i].have_base=pairs[i].have_revised=true;
    }
    AlignResult r=rigid_align(pairs,5,1e-4f);
    CHECK(r.status==ALIGN_OK,"known rotation aligns");
    Vec out=rigid_apply(&r.rigid,(Vec){1,0,0});
    CHECK(fabsf(out.x)<1e-4f && fabsf(out.y-1)<1e-4f && fabsf(out.z)<1e-4f,
          "Rz90 direction wrong: (%g %g %g)",out.x,out.y,out.z);
    /* 纯转动平移应接近零 */
    CHECK(fabsf(r.rigid.t.x)<1e-4f && fabsf(r.rigid.t.y)<1e-4f && fabsf(r.rigid.t.z)<1e-4f,
          "pure rotation should have near-zero translation");
}

static void test_raster_pick_agreement(void) {
    Mesh mesh={0};
    CHECK(cube_mesh(&mesh,2),"agreement cube");
    Compare compare={0};
    compare.base_mesh=mesh;
    compare.rigid=rigid_identity();
    compare.base_target=(Vec){0};
    compare.orbit_radius=8;
    compare.base_yaw=.6f; compare.base_pitch=.35f; compare.base_zoom=1;
    Frame frame, dummy;
    CHECK(frame_init(&frame,100,100) && frame_init(&dummy,100,100),"agreement frames");
    compare_render_calib(&compare,&frame,&dummy);
    Camera camera=compare_calib_camera(&compare,0);
    int checked=0, agreed=0;
    for (int y=0;y<100;y+=4) for (int x=0;x<100;x+=4) {
        float ndc_x=((float)x+.5f)/100*2-1, ndc_y=1-((float)y+.5f)/100*2;
        RayHit hit=ortho_pick(&mesh,NULL,camera,ndc_x,ndc_y,1);
        size_t idx=(size_t)y*100+x;
        bool raster_hit=frame.owner[idx]!=0;
        CHECK(hit.hit==raster_hit,"pick/raster occupancy mismatch at %d,%d",x,y);
        if (hit.hit && raster_hit) {
            float view_z=camera_space(camera,hit.point).z;
            CHECK(fabsf(view_z-frame.depth[idx])<1e-3f,
                  "pick depth %.4f vs raster %.4f",view_z,frame.depth[idx]);
            agreed++;
        }
        checked++;
    }
    CHECK(checked>100 && agreed>30,"enough overlapping samples (%d agreed)",agreed);
    frame_destroy(&frame);
    frame_destroy(&dummy);
    mesh_destroy(&mesh);
}

int main(void) {
    test_align_random();
    test_reject_rules();
    test_confirm_keeps_previous();
    test_pick_and_proof();
    test_obj_pipeline();
    test_anchor_persistence();
    test_angled_pick_consistency();
    test_known_rotation_direction();
    test_raster_pick_agreement();
    if (failures) { printf("%d FAILURE(S)\n",failures); return 1; }
    printf("all core checks passed\n");
    return 0;
}
