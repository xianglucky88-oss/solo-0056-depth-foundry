#include "foundry.h"
#include <math.h>

static XForm frame_at(DVec origin,Mat3 linear) { return (XForm){linear,origin}; }

void sample_scene_setup(Scene *scene) {
    scene_init(scene);

    /* Stage floor. */
    size_t floor_id=scene_add_node(scene,"Stage",(Color){69,83,106});
    if (!mesh_floor(&scene->nodes[floor_id].mesh)) { scene_destroy(scene); return; }

    /* Shell: rotated and non-uniformly scaled, so reparenting under it is a
       real change of parent frame. */
    size_t shell=scene_add_node(scene,"Outer shell",(Color){240,140,91});
    if (!mesh_box(&scene->nodes[shell].mesh,1.8,1.4,1.2)) { scene_destroy(scene); return; }
    Mat3 shell_rot=mat_mul(mat_rotation((DVec){0,1,0},0.35),
                           mat_rotation((DVec){0,0,1},0.12));
    Mat3 shell_scale=mat_identity();
    shell_scale.m[0][0]=1.25; shell_scale.m[1][1]=0.8; shell_scale.m[2][2]=1.05;
    scene->nodes[shell].local=frame_at((DVec){-1.4,0.75,0.1},
                                       mat_mul(shell_rot,shell_scale));

    /* Tilted bracket carrying the nameplate. */
    size_t bracket=scene_add_node(scene,"Tilted bracket",(Color){83,197,177});
    if (!mesh_box(&scene->nodes[bracket].mesh,0.45,1.7,0.45)) { scene_destroy(scene); return; }
    Mat3 bracket_rot=mat_mul(mat_rotation((DVec){0,0,1},0.5),
                             mat_rotation((DVec){1,0,0},-0.25));
    scene->nodes[bracket].local=frame_at((DVec){1.1,1.0,0.6},bracket_rot);

    /* Nameplate hung under the bracket, offset along the bracket's local Y. */
    size_t plate=scene_add_node(scene,"Nameplate",(Color){235,210,120});
    if (!mesh_box(&scene->nodes[plate].mesh,0.9,0.32,0.12)) { scene_destroy(scene); return; }
    scene->nodes[plate].local=(XForm){mat_identity(),(DVec){0,1.1,0}};
    scene->nodes[bracket].children[scene->nodes[bracket].child_count++]=(int)plate;
    scene->nodes[plate].parent=(int)bracket;

    /* Thin baffle outside the bracket subtree. */
    size_t baffle=scene_add_node(scene,"Thin baffle",(Color){150,160,220});
    if (!mesh_plate(&scene->nodes[baffle].mesh,2.6,2.4,0.02)) { scene_destroy(scene); return; }
    scene->nodes[baffle].local=frame_at((DVec){3.0,1.1,0.6},
                                        mat_rotation((DVec){0,1,0},0.18));
    scene_update(scene);
}

bool sample_scene(Scene *scene) {
    sample_scene_setup(scene);
    return scene->count>0;
}
