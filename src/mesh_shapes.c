#include "foundry.h"

static bool push_quad(Mesh *mesh,const Vec v[4]) {
    return mesh_push(mesh,(Triangle){{v[0],v[1],v[2]}}) &&
           mesh_push(mesh,(Triangle){{v[0],v[2],v[3]}});
}

/* Axis-aligned box with full side lengths (sx, sy, sz), centered at origin. */
bool mesh_box(Mesh *mesh,double sx,double sy,double sz) {
    float hx=(float)(sx*.5), hy=(float)(sy*.5), hz=(float)(sz*.5);
    Vec p[8]={{-hx,-hy,-hz},{hx,-hy,-hz},{hx,hy,-hz},{-hx,hy,-hz},
              {-hx,-hy,hz},{hx,-hy,hz},{hx,hy,hz},{-hx,hy,hz}};
    const int quads[][4]={{0,3,2,1},{4,5,6,7},{0,4,7,3},
                          {1,2,6,5},{3,7,6,2},{0,1,5,4}};
    for (size_t i=0;i<sizeof(quads)/sizeof(*quads);i++) {
        Vec face[4];
        for (int j=0;j<4;j++) face[j]=p[quads[i][j]];
        if (!push_quad(mesh,face)) return false;
    }
    return true;
}

/* A thin rectangular baffle standing in the XY plane, centered at origin. */
bool mesh_plate(Mesh *mesh,double width,double height,double thickness) {
    return mesh_box(mesh,width,height,thickness);
}
