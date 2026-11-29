#include "foundry.h"

void scene_destroy(Scene *scene) {
    for (size_t i=0;i<scene->count;i++) mesh_destroy(&scene->objects[i].mesh);
    *scene=(Scene){0};
}

bool sample_scene(Scene *scene) {
    *scene=(Scene){.objects={
        {.position={0,.82f,.12f},.angle=.3f,.scale=.62f,.opacity=1,.color={240,140,91},.name="Sienna core"},
        {.position={0,.82f,.12f},.angle=.3f,.scale=.82f,.opacity=.38f,.color={120,196,255},.name="Azure shell"},
        {.position={0,.82f,.12f},.angle=.3f,.scale=1.02f,.opacity=.24f,.color={83,197,177},.name="Jade shell"},
        {.position={0,0,0},.scale=1,.opacity=1,.color={69,83,106},.name="Stage"}
    },.count=4};
    bool okay=mesh_cube(&scene->objects[0].mesh) && mesh_cube(&scene->objects[1].mesh)
        && mesh_cube(&scene->objects[2].mesh) && mesh_floor(&scene->objects[3].mesh);
    if (!okay) scene_destroy(scene);
    return okay;
}
