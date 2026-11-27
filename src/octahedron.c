#include "foundry.h"

bool mesh_octahedron(Mesh *mesh) {
    const Vec ring[]={{1,0,0},{0,0,1},{-1,0,0},{0,0,-1}};
    Vec top={0,1.3f,0}, bottom={0,-1.3f,0};
    for (int i=0;i<4;i++) {
        Vec a=ring[i],b=ring[(i+1)%4];
        if (!mesh_push(mesh,(Triangle){{a,top,b}}) || !mesh_push(mesh,(Triangle){{a,b,bottom}})) return false;
    }
    return true;
}
