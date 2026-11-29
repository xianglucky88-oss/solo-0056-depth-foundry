#include "foundry.h"
#include <math.h>

bool scene_add_obj(Scene *scene,const char *path) {
    if (scene->count>=MAX_NODES || scene->imports>=MAX_IMPORT) return false;
    size_t index=scene_add_node(scene,"Imported surface",(Color){123,181,198});
    Node *object=&scene->nodes[index];
    if (!mesh_obj(&object->mesh,path)) {
        mesh_destroy(&object->mesh);
        scene->count--;
        return false;
    }
    Vec low=object->mesh.faces[0].v[0], high=low;
    for (size_t i=0;i<object->mesh.count;i++) for (int j=0;j<3;j++) {
        Vec v=object->mesh.faces[i].v[j];
        low=(Vec){fminf(low.x,v.x),fminf(low.y,v.y),fminf(low.z,v.z)};
        high=(Vec){fmaxf(high.x,v.x),fmaxf(high.y,v.y),fmaxf(high.z,v.z)};
    }
    Vec center=scale(add(low,high),.5f), size=subtract(high,low);
    float span=fmaxf(size.y,fmaxf(size.x,size.z));
    if (span<1e-6f) {
        mesh_destroy(&object->mesh);
        scene->count--;
        return false;
    }
    for (size_t i=0;i<object->mesh.count;i++) for (int j=0;j<3;j++)
        object->mesh.faces[i].v[j]=subtract(object->mesh.faces[i].v[j],center);
    float fit=1.6f/span;
    object->local=(XForm){
        .a=(Mat3){{{fit,0,0},{0,fit,0},{0,0,fit}}},
        .t={0,(double)size.y*fit*.5,1.4+((double)scene->imports)*.55}};
    scene->imports++;
    scene_update(scene);
    return true;
}
