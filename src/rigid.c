#include "foundry.h"
#include "eigen.h"
#include <math.h>
#include <string.h>

Rigid rigid_identity(void) {
    Rigid r={0};
    r.m[0][0]=r.m[1][1]=r.m[2][2]=1;
    return r;
}

Vec rigid_apply(const Rigid *rigid,Vec p) {
    return (Vec){
        rigid->m[0][0]*p.x+rigid->m[0][1]*p.y+rigid->m[0][2]*p.z+rigid->t.x,
        rigid->m[1][0]*p.x+rigid->m[1][1]*p.y+rigid->m[1][2]*p.z+rigid->t.y,
        rigid->m[2][0]*p.x+rigid->m[2][1]*p.y+rigid->m[2][2]*p.z+rigid->t.z
    };
}

Rigid rigid_inverse(const Rigid *rigid) {
    Rigid out={0};
    for (int i=0;i<3;i++) for (int j=0;j<3;j++) out.m[i][j]=rigid->m[j][i];
    Vec rt={
        rigid->m[0][0]*rigid->t.x+rigid->m[1][0]*rigid->t.y+rigid->m[2][0]*rigid->t.z,
        rigid->m[0][1]*rigid->t.x+rigid->m[1][1]*rigid->t.y+rigid->m[2][1]*rigid->t.z,
        rigid->m[0][2]*rigid->t.x+rigid->m[1][2]*rigid->t.y+rigid->m[2][2]*rigid->t.z
    };
    out.t=(Vec){-rt.x,-rt.y,-rt.z};
    return out;
}

static float vec_component(Vec v,int i) { return i==0 ? v.x : i==1 ? v.y : v.z; }

/* 点到直线 AB 的最大垂直距离（绝对值），全部重合返回 0 */
static float max_line_deviation(const Vec *points,size_t count,Vec a,Vec b,float line_length) {
    if (line_length<=0) return 0;
    Vec dir=scale(subtract(b,a),1/line_length);
    float worst=0;
    for (size_t i=0;i<count;i++) {
        Vec rel=subtract(points[i],a);
        float along=dot(rel,dir);
        Vec perp=subtract(rel,scale(dir,along));
        float d=sqrtf(dot(perp,perp));
        if (d>worst) worst=d;
    }
    return worst;
}

bool points_collinear(const Vec *points,size_t count,float span) {
    if (count<2) return true;
    float farthest=0;
    size_t ia=0,ib=0;
    for (size_t i=0;i<count;i++) for (size_t j=i+1;j<count;j++) {
        float d=sqrtf(dot(subtract(points[i],points[j]),subtract(points[i],points[j])));
        if (d>farthest) { farthest=d; ia=i; ib=j; }
    }
    if (farthest<=1e-9f*fmaxf(span,1.0f)) return true;
    float deviation=max_line_deviation(points,count,points[ia],points[ib],farthest);
    return deviation<=1e-5f*fmaxf(span,1.0f);
}

const char *align_message(AlignStatus status) {
    switch (status) {
        case ALIGN_TOO_FEW: return "至少需要三对定位点。";
        case ALIGN_BASE_COLLINEAR: return "基准定位点几乎全在一条直线上，转动无法唯一确定，请在不同部位补点。";
        case ALIGN_REVISED_COLLINEAR: return "改版定位点几乎全在一条直线上，转动无法唯一确定，请在不同部位补点。";
        case ALIGN_NOT_UNIQUE: return "定位点分布退化，对齐结果不唯一，请增加或重新分布定位点。";
        case ALIGN_OVER_TOLERANCE: return "有定位点对超出定位容差，未应用此次对齐，此前生效的对齐保持不变。";
        default: return "对齐完成。";
    }
}

static Rigid quaternion_rigid(const float q[4],Vec base_center,Vec revised_center) {
    float q0=q[0],q1=q[1],q2=q[2],q3=q[3];
    Rigid r={0};
    r.m[0][0]=1-2*(q2*q2+q3*q3); r.m[0][1]=2*(q1*q2-q3*q0);    r.m[0][2]=2*(q1*q3+q2*q0);
    r.m[1][0]=2*(q1*q2+q3*q0);    r.m[1][1]=1-2*(q1*q1+q3*q3); r.m[1][2]=2*(q2*q3-q1*q0);
    r.m[2][0]=2*(q1*q3-q2*q0);    r.m[2][1]=2*(q2*q3+q1*q0);   r.m[2][2]=1-2*(q1*q1+q2*q2);
    Vec rotated={
        r.m[0][0]*revised_center.x+r.m[0][1]*revised_center.y+r.m[0][2]*revised_center.z,
        r.m[1][0]*revised_center.x+r.m[1][1]*revised_center.y+r.m[1][2]*revised_center.z,
        r.m[2][0]*revised_center.x+r.m[2][1]*revised_center.y+r.m[2][2]*revised_center.z
    };
    r.t=subtract(base_center,rotated);
    return r;
}

AlignResult rigid_align(const AnchorPair *pairs,size_t count,float tolerance) {
    AlignResult result={0};
    result.status=ALIGN_NOT_UNIQUE;
    if (count<3) { result.status=ALIGN_TOO_FEW; return result; }
    Vec *base=__builtin_alloca(count*sizeof(Vec));
    Vec *revised=__builtin_alloca(count*sizeof(Vec));
    Vec bc={0}, rc={0};
    for (size_t i=0;i<count;i++) {
        base[i]=pairs[i].base;
        revised[i]=pairs[i].revised;
        bc=add(bc,base[i]);
        rc=add(rc,revised[i]);
    }
    float inv=1.0f/(float)count;
    bc=scale(bc,inv); rc=scale(rc,inv);
    float span=0;
    for (size_t i=0;i<count;i++) {
        float db=sqrtf(dot(subtract(base[i],bc),subtract(base[i],bc)));
        float dr=sqrtf(dot(subtract(revised[i],rc),subtract(revised[i],rc)));
        if (db>span) span=db;
        if (dr>span) span=dr;
    }
    if (points_collinear(base,count,span)) { result.status=ALIGN_BASE_COLLINEAR; return result; }
    if (points_collinear(revised,count,span)) { result.status=ALIGN_REVISED_COLLINEAR; return result; }
    /* Horn 四元数法：S = Σ l' r'^T */
    float s[3][3]={{0}};
    for (size_t i=0;i<count;i++) {
        Vec r=subtract(base[i],bc), l=subtract(revised[i],rc);
        for (int a=0;a<3;a++) for (int b=0;b<3;b++) s[a][b]+=vec_component(l,a)*vec_component(r,b);
    }
    float n[4][4]={{0}};
    n[0][0]=s[0][0]+s[1][1]+s[2][2];
    n[0][1]=n[1][0]=s[1][2]-s[2][1];
    n[0][2]=n[2][0]=s[2][0]-s[0][2];
    n[0][3]=n[3][0]=s[0][1]-s[1][0];
    n[1][1]=s[0][0]-s[1][1]-s[2][2];
    n[1][2]=n[2][1]=s[0][1]+s[1][0];
    n[1][3]=n[3][1]=s[2][0]+s[0][2];
    n[2][2]=-s[0][0]+s[1][1]-s[2][2];
    n[2][3]=n[3][2]=s[1][2]+s[2][1];
    n[3][3]=-s[0][0]-s[1][1]+s[2][2];
    float eigenvalues[4], vectors[4][4];
    if (!symmetric_eigen(n,eigenvalues,vectors,4)) { result.status=ALIGN_NOT_UNIQUE; return result; }
    float gap=eigenvalues[3]-eigenvalues[2];
    float scale_ref=fabsf(eigenvalues[3])+1e-12f;
    if (gap<1e-8f*scale_ref) { result.status=ALIGN_NOT_UNIQUE; return result; }
    float q[4]={vectors[0][3],vectors[1][3],vectors[2][3],vectors[3][3]};
    Rigid candidate=quaternion_rigid(q,bc,rc);
    /* 反射解（共面等退化情形）拒绝 */
    float det=0;
    for (int k=0;k<3;k++) {
        float minor[2][2];
        int row=0;
        for (int i=0;i<3;i++) if (i!=k) {
            int col=0;
            for (int j=1;j<3;j++) { minor[row][col++]=candidate.m[i][j]; }
            row++;
        }
        float cof=minor[0][0]*minor[1][1]-minor[0][1]*minor[1][0];
        det+=(k%2 ? -1 : 1)*candidate.m[k][0]*cof;
    }
    if (det<=0 || !isfinite(det)) { result.status=ALIGN_NOT_UNIQUE; return result; }
    /* 残差校验：任何一对超出定位容差即拒绝，保留旧对齐 */
    float worst=0;
    size_t worst_pair=0;
    for (size_t i=0;i<count;i++) {
        Vec mapped=rigid_apply(&candidate,revised[i]);
        float d=sqrtf(dot(subtract(mapped,base[i]),subtract(mapped,base[i])));
        if (d>worst) { worst=d; worst_pair=i; }
    }
    if (worst>tolerance) {
        result.status=ALIGN_OVER_TOLERANCE;
        result.over_pair=worst_pair;
        result.over_distance=worst;
        result.max_distance=worst;
        return result;
    }
    result.status=ALIGN_OK;
    result.rigid=candidate;
    result.max_distance=worst;
    return result;
}
