#include "foundry.h"
#include <math.h>

static bool fit_object(Object *object) {
    Vec low=object->mesh.faces[0].v[0], high=low;
    for (size_t i=0;i<object->mesh.count;i++) for (int j=0;j<3;j++) {
        Vec v=object->mesh.faces[i].v[j];
        low=(Vec){fminf(low.x,v.x),fminf(low.y,v.y),fminf(low.z,v.z)};
        high=(Vec){fmaxf(high.x,v.x),fmaxf(high.y,v.y),fmaxf(high.z,v.z)};
    }
    Vec center=scale(add(low,high),.5f), size=subtract(high,low);
    float span=fmaxf(size.y,fmaxf(size.x,size.z));
    if (span<1e-6f) return false;
    for (size_t i=0;i<object->mesh.count;i++) for (int j=0;j<3;j++) object->mesh.faces[i].v[j]=subtract(object->mesh.faces[i].v[j],center);
    object->scale=1.6f/span;
    object->position=(Vec){0,size.y*object->scale*.5f,0};
    object->angle=0;
    return true;
}

bool scene_add_obj(Scene *scene,const char *path) {
    if (scene->count>=sizeof(scene->objects)/sizeof(*scene->objects)) return false;
    Object object={.color={123,181,198},.name="Imported surface"};
    if (!mesh_obj(&object.mesh,path)) { mesh_destroy(&object.mesh); return false; }
    if (!fit_object(&object)) { mesh_destroy(&object.mesh); return false; }
    object.position.z=1.4f+((float)scene->count-3)*.55f;
    scene->objects[scene->count++]=object;
    return true;
}

bool scene_replace_obj(Scene *scene,size_t slot,const char *path,const char *required_group) {
    if (slot>=scene->count) return false;
    Object object={.color={123,181,198},.name="Imported surface"};
    if (!mesh_obj(&object.mesh,path)) { mesh_destroy(&object.mesh); return false; }
    size_t face;
    if (!object_inspect_face(&object,required_group,&face)) { mesh_destroy(&object.mesh); return false; }
    if (!fit_object(&object)) { mesh_destroy(&object.mesh); return false; }
    object.position.z=1.4f+((float)slot-3)*.55f;
    mesh_destroy(&scene->objects[slot].mesh);
    scene->objects[slot]=object;
    return true;
}
