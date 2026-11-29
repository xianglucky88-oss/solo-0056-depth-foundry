#include "foundry.h"

void scene_destroy(Scene *scene) {
    for (size_t i=0;i<scene->count;i++) mesh_destroy(&scene->objects[i].mesh);
    *scene=(Scene){0};
}

bool sample_scene(Scene *scene) {
    *scene=(Scene){.objects={
        {.position={-1,.95f,0},.angle=.3f,.scale=.8f,.color={240,140,91},.name="Hollow block"},
        {.position={1,.9f,-.2f},.angle=.5f,.scale=.69f,.color={83,197,177},.name="Jade octahedron"},
        {.scale=1,.color={69,83,106},.name="Stage"}
    },.count=3};
    bool okay=mesh_hollow_cube(&scene->objects[0].mesh) && mesh_octahedron(&scene->objects[1].mesh) && mesh_floor(&scene->objects[2].mesh);
    if (!okay) scene_destroy(scene);
    return okay;
}
