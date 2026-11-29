#include "foundry.h"

bool mesh_octahedron(Mesh *mesh) {
    const Vec ring[]={{1,0,0},{0,0,1},{-1,0,0},{0,0,-1}};
    Vec top={0,1.3f,0}, bottom={0,-1.3f,0};
    const uint32_t top_id=4, bottom_id=5;
    for (int i=0;i<4;i++) {
        uint32_t a=(uint32_t)i, b=(uint32_t)((i+1)%4);
        const uint32_t tri_top[3]={a,top_id,b};
        const uint32_t tri_bottom[3]={a,b,bottom_id};
        if (!mesh_index_push(mesh,(Triangle){{ring[i],top,ring[(i+1)%4]}},tri_top) ||
            !mesh_index_push(mesh,(Triangle){{ring[i],ring[(i+1)%4],bottom}},tri_bottom)) return false;
    }
    return true;
}
