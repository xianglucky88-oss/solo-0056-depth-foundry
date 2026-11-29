#include "foundry.h"

bool mesh_cube(Mesh *mesh) {
    const Vec v[]={{-1,-1,-1},{1,-1,-1},{1,1,-1},{-1,1,-1},{-1,-1,1},{1,-1,1},{1,1,1},{-1,1,1}};
    const size_t quads[][4]={{0,3,2,1},{4,5,6,7},{0,4,7,3},{1,2,6,5},{3,7,6,2},{0,1,5,4}};
    size_t index[12*3], faces=0;
    for (size_t i=0;i<sizeof(quads)/sizeof(*quads);i++) {
        const size_t *p=quads[i];
        index[faces*3+0]=p[0]; index[faces*3+1]=p[1]; index[faces*3+2]=p[2]; faces++;
        index[faces*3+0]=p[0]; index[faces*3+1]=p[2]; index[faces*3+2]=p[3]; faces++;
    }
    return mesh_indexed(mesh,v,sizeof(v)/sizeof(*v),index,faces) && mesh_compile(mesh);
}
