#include "foundry.h"

bool mesh_floor(Mesh *mesh) {
    const Vec v[]={{-6,0,-5},{6,0,5},{6,0,-5},{-6,0,5}};
    const size_t index[]={0,2,1, 0,3,2};
    return mesh_indexed(mesh,v,4,index,2) && mesh_compile(mesh);
}
