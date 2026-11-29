#include "foundry.h"

bool mesh_octahedron(Mesh *mesh) {
    const Vec v[]={{1,0,0},{0,0,1},{-1,0,0},{0,0,-1},{0,1.3f,0},{0,-1.3f,0}};
    enum { R0=0,R1=1,R2=2,R3=3,TOP=4,BOTTOM=5 };
    const size_t faces_idx[][3]={
        {R0,TOP,R1},{R0,R1,BOTTOM},
        {R1,TOP,R2},{R1,R2,BOTTOM},
        {R2,TOP,R3},{R2,R3,BOTTOM},
        {R3,TOP,R0},{R3,R0,BOTTOM}
    };
    size_t index[sizeof(faces_idx)/sizeof(*faces_idx)*3];
    for (size_t i=0;i<sizeof(faces_idx)/sizeof(*faces_idx);i++)
        for (int k=0;k<3;k++) index[i*3+k]=faces_idx[i][k];
    return mesh_indexed(mesh,v,sizeof(v)/sizeof(*v),index,sizeof(faces_idx)/sizeof(*faces_idx))
        && mesh_compile(mesh);
}
