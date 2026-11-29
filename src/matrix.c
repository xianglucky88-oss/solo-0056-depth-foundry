#include "foundry.h"
#include <math.h>

DVec dvec(double x,double y,double z) { return (DVec){x,y,z}; }
DVec dadd(DVec a,DVec b) { return (DVec){a.x+b.x,a.y+b.y,a.z+b.z}; }
DVec dsub(DVec a,DVec b) { return (DVec){a.x-b.x,a.y-b.y,a.z-b.z}; }
DVec dmul(DVec a,double s) { return (DVec){a.x*s,a.y*s,a.z*s}; }
double ddot(DVec a,DVec b) { return a.x*b.x+a.y*b.y+a.z*b.z; }
DVec dcross(DVec a,DVec b) {
    return (DVec){a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};
}
double dlen(DVec a) { return sqrt(ddot(a,a)); }
DVec dunit(DVec a) {
    double length=dlen(a);
    return length>0 ? dmul(a,1/length) : (DVec){0,0,0};
}
Vec fvec(DVec v) { return (Vec){(float)v.x,(float)v.y,(float)v.z}; }
DVec dvec_of(Vec v) { return (DVec){v.x,v.y,v.z}; }

Mat3 mat_identity(void) {
    Mat3 r={0};
    r.m[0][0]=r.m[1][1]=r.m[2][2]=1;
    return r;
}

Mat3 mat_mul(Mat3 a,Mat3 b) {
    Mat3 r={0};
    for (int i=0;i<3;i++) for (int j=0;j<3;j++) {
        double sum=0;
        for (int k=0;k<3;k++) sum+=a.m[i][k]*b.m[k][j];
        r.m[i][j]=sum;
    }
    return r;
}

DVec mat_apply(Mat3 a,DVec v) {
    return (DVec){
        a.m[0][0]*v.x+a.m[0][1]*v.y+a.m[0][2]*v.z,
        a.m[1][0]*v.x+a.m[1][1]*v.y+a.m[1][2]*v.z,
        a.m[2][0]*v.x+a.m[2][1]*v.y+a.m[2][2]*v.z};
}

Mat3 mat_rotation(DVec axis,double angle) {
    axis=dunit(axis);
    double c=cos(angle), s=sin(angle), k=1-c, x=axis.x, y=axis.y, z=axis.z;
    Mat3 r;
    r.m[0][0]=c+k*x*x;   r.m[0][1]=k*x*y-s*z; r.m[0][2]=k*x*z+s*y;
    r.m[1][0]=k*x*y+s*z; r.m[1][1]=c+k*y*y;   r.m[1][2]=k*y*z-s*x;
    r.m[2][0]=k*x*z-s*y; r.m[2][1]=k*y*z+s*x; r.m[2][2]=c+k*z*z;
    return r;
}

double mat_determinant(Mat3 a) {
    return a.m[0][0]*(a.m[1][1]*a.m[2][2]-a.m[1][2]*a.m[2][1])
         - a.m[0][1]*(a.m[1][0]*a.m[2][2]-a.m[1][2]*a.m[2][0])
         + a.m[0][2]*(a.m[1][0]*a.m[2][1]-a.m[1][1]*a.m[2][0]);
}

Mat3 mat_inverse(Mat3 a) {
    Mat3 r;
    double det=mat_determinant(a), inv=1/det;
    r.m[0][0]=(a.m[1][1]*a.m[2][2]-a.m[1][2]*a.m[2][1])*inv;
    r.m[0][1]=(a.m[0][2]*a.m[2][1]-a.m[0][1]*a.m[2][2])*inv;
    r.m[0][2]=(a.m[0][1]*a.m[1][2]-a.m[0][2]*a.m[1][1])*inv;
    r.m[1][0]=(a.m[1][2]*a.m[2][0]-a.m[1][0]*a.m[2][2])*inv;
    r.m[1][1]=(a.m[0][0]*a.m[2][2]-a.m[0][2]*a.m[2][0])*inv;
    r.m[1][2]=(a.m[0][2]*a.m[1][0]-a.m[0][0]*a.m[1][2])*inv;
    r.m[2][0]=(a.m[1][0]*a.m[2][1]-a.m[1][1]*a.m[2][0])*inv;
    r.m[2][1]=(a.m[2][0]*a.m[0][1]-a.m[2][1]*a.m[0][0])*inv;
    r.m[2][2]=(a.m[0][0]*a.m[1][1]-a.m[0][1]*a.m[1][0])*inv;
    return r;
}

XForm xform_identity(void) { return (XForm){mat_identity(),{0,0,0}}; }

DVec xform_point(XForm x,DVec p) { return dadd(mat_apply(x.a,p),x.t); }
DVec xform_vector(XForm x,DVec v) { return mat_apply(x.a,v); }

XForm xform_mul(XForm a,XForm b) {
    return (XForm){mat_mul(a.a,b.a),dadd(mat_apply(a.a,b.t),a.t)};
}

XForm xform_inverse(XForm x) {
    Mat3 inv=mat_inverse(x.a);
    return (XForm){inv,dmul(mat_apply(inv,x.t),-1)};
}

XForm xform_trs(DVec origin,Mat3 rotation,DVec sc) {
    Mat3 s=mat_identity();
    s.m[0][0]=sc.x; s.m[1][1]=sc.y; s.m[2][2]=sc.z;
    return (XForm){mat_mul(rotation,s),origin};
}

DVec xform_axis(XForm x,DVec local_axis) {
    return dunit(xform_vector(x,local_axis));
}
