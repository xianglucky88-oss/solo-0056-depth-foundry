#include "foundry.h"

bool mesh_floor(Mesh *mesh) {
    Vec a={-6,0,-5},b={6,0,-5},c={6,0,5},d={-6,0,5};
    return mesh_push(mesh,(Triangle){{a,c,b}}) && mesh_push(mesh,(Triangle){{a,d,c}});
}
