#include "foundry.h"
#include <math.h>

bool scene_add_obj(Scene *scene,const char *path) {
    if (scene->count>=sizeof(scene->objects)/sizeof(*scene->objects)) return false;
    Object object={.color={123,181,198},.name="Imported surface"};
    if (!mesh_obj(&object.mesh,&object.materials,path)) {
        mesh_destroy(&object.mesh);
        materials_destroy(&object.materials);
        paint_destroy(&object.paint);
        return false;
    }
    if (!paint_ensure(&object.paint,object.mesh.count)) {
        mesh_destroy(&object.mesh);
        materials_destroy(&object.materials);
        paint_destroy(&object.paint);
        return false;
    }
    Vec low=object.mesh.faces[0].v[0], high=low;
    for (size_t i=0;i<object.mesh.count;i++) for (int j=0;j<3;j++) {
        Vec v=object.mesh.faces[i].v[j];
        low=(Vec){fminf(low.x,v.x),fminf(low.y,v.y),fminf(low.z,v.z)};
        high=(Vec){fmaxf(high.x,v.x),fmaxf(high.y,v.y),fmaxf(high.z,v.z)};
    }
    Vec center=scale(add(low,high),.5f), size=subtract(high,low);
    float span=fmaxf(size.y,fmaxf(size.x,size.z));
    if (span<1e-6f) {
        mesh_destroy(&object.mesh);
        materials_destroy(&object.materials);
        paint_destroy(&object.paint);
        return false;
    }
    for (size_t i=0;i<object.mesh.count;i++) for (int j=0;j<3;j++) object.mesh.faces[i].v[j]=subtract(object.mesh.faces[i].v[j],center);
    object.scale=1.6f/span;
    object.position=(Vec){0,size.y*object.scale*.5f,1.4f+((float)scene->count-3)*.55f};
    scene->objects[scene->count++]=object;
    return true;
}
