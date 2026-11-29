#include "foundry.h"

bool mesh_floor(Mesh *mesh) {
    Vec a={-6,0,-5},b={6,0,-5},c={6,0,5},d={-6,0,5};
    const uint32_t tri_a[3]={0,2,1};
    const uint32_t tri_b[3]={0,3,2};
    return mesh_index_push(mesh,(Triangle){{a,c,b}},tri_a) &&
           mesh_index_push(mesh,(Triangle){{a,d,c}},tri_b);
}
