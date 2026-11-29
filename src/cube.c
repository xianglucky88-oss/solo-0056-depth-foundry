#include "foundry.h"

bool mesh_cube(Mesh *mesh) {
    const Vec v[]={{-1,-1,-1},{1,-1,-1},{1,1,-1},{-1,1,-1},{-1,-1,1},{1,-1,1},{1,1,1},{-1,1,1}};
    const int quads[][4]={{0,3,2,1},{4,5,6,7},{0,4,7,3},{1,2,6,5},{3,7,6,2},{0,1,5,4}};
    for (size_t i=0;i<sizeof(quads)/sizeof(*quads);i++) {
        const int *p=quads[i];
        const uint32_t tri_a[3]={p[0],p[1],p[2]};
        const uint32_t tri_b[3]={p[0],p[2],p[3]};
        if (!mesh_index_push(mesh,(Triangle){{v[p[0]],v[p[1]],v[p[2]]}},tri_a) ||
            !mesh_index_push(mesh,(Triangle){{v[p[0]],v[p[2]],v[p[3]]}},tri_b)) return false;
    }
    return true;
}
