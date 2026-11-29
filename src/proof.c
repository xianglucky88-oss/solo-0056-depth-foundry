#include "foundry.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

bool proof_init(Proof *proof,int width,int height) {
    if (width<1 || height<1 || width>4096 || height>4096) return false;
    size_t count=(size_t)width*height;
    *proof=(Proof){
        .width=width,.height=height,
        .rgb=calloc(count,3),
        .base_z=malloc(count*sizeof(float)),
        .revised_z=malloc(count*sizeof(float)),
        .class_id=calloc(count,1)
    };
    if (!proof->rgb || !proof->base_z || !proof->revised_z || !proof->class_id) {
        proof_destroy(proof);
        return false;
    }
    for (size_t i=0;i<count;i++) { proof->base_z[i]=INFINITY; proof->revised_z[i]=INFINITY; }
    return true;
}

void proof_destroy(Proof *proof) {
    free(proof->rgb); free(proof->base_z); free(proof->revised_z); free(proof->class_id);
    *proof=(Proof){0};
}

typedef struct { float x,y,z; } OVertex;

static float proof_edge(const OVertex a,const OVertex b,float x,float y) {
    return (b.x-a.x)*(y-a.y)-(b.y-a.y)*(x-a.x);
}

static OVertex proof_project(const Proof *proof,Camera camera,Vec p) {
    float half_height=camera.fit_radius/camera.zoom;
    float half_width=half_height*proof->width/proof->height;
    return (OVertex){
        proof->width*.5f+(p.x/half_width)*(proof->width*.5f),
        proof->height*.5f-(p.y/half_height)*(proof->height*.5f),
        p.z
    };
}

/* 深度从经过相机且垂直于视线的平面起算：视空间 z 即沿视线距离（基准 OBJ 长度单位）。
   保留每个像素中心处近裁后可见的最前表面。 */
static void proof_raster(Proof *proof,const OVertex v[3],float *zbuf) {
    float area=proof_edge(v[0],v[1],v[2].x,v[2].y);
    if (fabsf(area)<1e-7f) return;
    for (int k=0;k<3;k++) if (!isfinite(v[k].x) || !isfinite(v[k].y) || !isfinite(v[k].z)) return;
    float min_x=fmaxf(0,floorf(fminf(v[0].x,fminf(v[1].x,v[2].x))));
    float max_x=fminf(proof->width-1,ceilf(fmaxf(v[0].x,fmaxf(v[1].x,v[2].x))));
    float min_y=fmaxf(0,floorf(fminf(v[0].y,fminf(v[1].y,v[2].y))));
    float max_y=fminf(proof->height-1,ceilf(fmaxf(v[0].y,fmaxf(v[1].y,v[2].y))));
    if (min_x>max_x || min_y>max_y) return;
    for (int y=(int)min_y;y<=(int)max_y;y++) for (int x=(int)min_x;x<=(int)max_x;x++) {
        float px=x+.5f, py=y+.5f;
        float a=proof_edge(v[1],v[2],px,py)/area;
        float b=proof_edge(v[2],v[0],px,py)/area;
        float c=proof_edge(v[0],v[1],px,py)/area;
        if (a<0 || b<0 || c<0) continue; /* 标准 edge 权重：内部点均非负，与屏幕绕序无关 */
        float z=a*v[0].z+b*v[1].z+c*v[2].z;
        size_t index=(size_t)y*proof->width+x;
        if (z<zbuf[index]) zbuf[index]=z;
    }
}

static void proof_draw_mesh(Proof *proof,const Mesh *mesh,const Rigid *rigid,Camera camera,float *zbuf) {
    for (size_t i=0;i<mesh->count;i++) {
        Triangle world;
        for (int k=0;k<3;k++) world.v[k]=rigid ? rigid_apply(rigid,mesh->faces[i].v[k]) : mesh->faces[i].v[k];
        Vec normal=face_normal(world);
        if (dot(normal,camera.forward)>-1e-9f) continue; /* 正面法向与视线反向，点积为负 */
        Triangle view;
        for (int k=0;k<3;k++) view.v[k]=camera_space(camera,world.v[k]);
        Vec polygon[4];
        size_t count=clip_near(view,camera.near,polygon); /* 近裁 */
        if (count<3) continue;
        OVertex origin=proof_project(proof,camera,polygon[0]);
        for (size_t j=1;j+1<count;j++) {
            OVertex tri[3]={origin,proof_project(proof,camera,polygon[j]),proof_project(proof,camera,polygon[j+1])};
            proof_raster(proof,tri,zbuf);
        }
    }
}

static const Color COLOR_BACKGROUND={17,23,33};
static const Color COLOR_BASE_ONLY={92,138,176};   /* 只露出基准：缺料（改版没有） */
static const Color COLOR_REVISED_ONLY={232,118,84}; /* 只露出改版：添料 */
static const Color COLOR_NEAR={238,170,64};         /* 改版更近：朝相机添料 */
static const Color COLOR_FAR={76,176,196};          /* 改版更远：离相机缺料 */
static const Color COLOR_MATCH={150,160,172};       /* 深度一致 */

void proof_render(Proof *proof,const Compare *compare,Camera camera) {
    size_t count=(size_t)proof->width*proof->height;
    for (size_t i=0;i<count;i++) {
        proof->base_z[i]=INFINITY;
        proof->revised_z[i]=INFINITY;
        proof->class_id[i]=PROOF_BACKGROUND;
    }
    proof_draw_mesh(proof,&compare->base_mesh,NULL,camera,proof->base_z);
    proof_draw_mesh(proof,&compare->revised_mesh,&compare->rigid,camera,proof->revised_z);
    float tolerance=compare->depth_tolerance;
    for (size_t i=0;i<count;i++) {
        bool base_visible=isfinite(proof->base_z[i]);
        bool revised_visible=isfinite(proof->revised_z[i]);
        Color color=COLOR_BACKGROUND;
        ProofClass kind=PROOF_BACKGROUND;
        if (base_visible && revised_visible) {
            float delta=proof->revised_z[i]-proof->base_z[i]; /* 视空间 z 越大越远：正值=改版更远 */
            if (delta>tolerance) { kind=PROOF_FAR; color=COLOR_FAR; }
            else if (delta<-tolerance) { kind=PROOF_NEAR; color=COLOR_NEAR; }
            else { kind=PROOF_MATCH; color=COLOR_MATCH; }
        } else if (base_visible) {
            kind=PROOF_BASE_ONLY; color=COLOR_BASE_ONLY;
        } else if (revised_visible) {
            kind=PROOF_REVISED_ONLY; color=COLOR_REVISED_ONLY;
        }
        proof->class_id[i]=kind;
        proof->rgb[3*i]=color.r;
        proof->rgb[3*i+1]=color.g;
        proof->rgb[3*i+2]=color.b;
    }
}

ProofClass proof_classify(const Proof *proof,int x,int y,float *base_depth,float *revised_depth,float *delta) {
    if (base_depth) *base_depth=NAN;
    if (revised_depth) *revised_depth=NAN;
    if (delta) *delta=NAN;
    if (x<0 || y<0 || x>=proof->width || y>=proof->height) return PROOF_BACKGROUND;
    size_t i=(size_t)y*proof->width+x;
    if (isfinite(proof->base_z[i]) && base_depth) *base_depth=proof->base_z[i];
    if (isfinite(proof->revised_z[i]) && revised_depth) *revised_depth=proof->revised_z[i];
    if (isfinite(proof->base_z[i]) && isfinite(proof->revised_z[i]) && delta)
        *delta=proof->revised_z[i]-proof->base_z[i];
    return (ProofClass)proof->class_id[i];
}
