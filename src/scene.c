#include "foundry.h"

static bool attach_sample(Object *object,bool (*build)(Mesh *)) {
    if (!build(&object->mesh)) return false;
    size_t material=materials_lookup_or_add(&object->materials,"default");
    for (size_t i=0;i<object->mesh.count;i++) {
        if (!materials_push(&object->materials,(uint8_t)material)) return false;
    }
    return paint_ensure(&object->paint,object->mesh.count);
}

void scene_destroy(Scene *scene) {
    for (size_t i=0;i<scene->count;i++) {
        mesh_destroy(&scene->objects[i].mesh);
        materials_destroy(&scene->objects[i].materials);
        paint_destroy(&scene->objects[i].paint);
    }
    *scene=(Scene){0};
}

bool sample_scene(Scene *scene) {
    *scene=(Scene){.objects={
        {.position={-1,.85f,0},.angle=.3f,.scale=.85f,.color={240,140,91},.name="Sienna block"},
        {.position={1,.9f,-.2f},.angle=.5f,.scale=.69f,.color={83,197,177},.name="Jade octahedron"},
        {.scale=1,.color={69,83,106},.name="Stage"}
    },.count=3};
    bool okay=attach_sample(&scene->objects[0],mesh_cube)
        && attach_sample(&scene->objects[1],mesh_octahedron)
        && attach_sample(&scene->objects[2],mesh_floor);
    if (!okay) scene_destroy(scene);
    return okay;
}
