#include "foundry.h"
#include <string.h>

static const DVec AXIS[3]={{1,0,0},{0,1,0},{0,0,1}};

void scene_init(Scene *scene) { memset(scene,0,sizeof(*scene)); }

void scene_destroy(Scene *scene) {
    for (size_t i=0;i<scene->count;i++)
        if (scene->nodes[i].active) mesh_destroy(&scene->nodes[i].mesh);
    memset(scene,0,sizeof(*scene));
}

size_t scene_add_node(Scene *scene,const char *name,Color color) {
    size_t index=scene->count++;
    Node *node=&scene->nodes[index];
    node->active=true;
    node->color=color;
    node->name=name;
    node->parent=-1;
    node->local=node->world=xform_identity();
    return index;
}

static void update_world(Scene *scene,size_t index) {
    /* Iterative pre-order walk so each node is visited once. */
    int stack[MAX_NODES];
    size_t top=0;
    stack[top++]=(int)index;
    while (top>0) {
        int id=stack[--top];
        Node *node=&scene->nodes[id];
        if (node->parent<0) node->world=node->local;
        else node->world=xform_mul(scene->nodes[node->parent].world,node->local);
        for (size_t i=0;i<node->child_count;i++) stack[top++]=node->children[i];
    }
}

void scene_update(Scene *scene) {
    for (size_t i=0;i<scene->count;i++) {
        Node *node=&scene->nodes[i];
        if (!node->active) continue;
        if (node->hull.count==0 && node->mesh.count>0) node->hull=mesh_hull(&node->mesh);
    }
    for (size_t i=0;i<scene->count;i++)
        if (scene->nodes[i].active && scene->nodes[i].parent<0) update_world(scene,i);
}

bool node_is_ancestor(const Scene *scene,size_t ancestor,size_t node) {
    int p=(int)node;
    while (p>=0) {
        if ((size_t)p==ancestor) return true;
        p=scene->nodes[p].parent;
    }
    return false;
}

/* Preserve the node's world transform (and therefore every world position and
   the world directions of its local axes) while changing its parent. */
bool scene_reparent(Scene *scene,size_t node,int new_parent) {
    if (node>=scene->count || !scene->nodes[node].active) return false;
    if (new_parent==scene->nodes[node].parent) return false;
    if ((int)node==new_parent) return false;                       /* under itself */
    if (new_parent>=0 && node_is_ancestor(scene,node,(size_t)new_parent)) return false;

    scene_update(scene);
    XForm keep=scene->nodes[node].world;
    XForm parent_world=new_parent>=0 ? scene->nodes[new_parent].world : xform_identity();
    XForm next_local=xform_mul(xform_inverse(parent_world),keep);

    int old=scene->nodes[node].parent;
    if (old>=0) {
        Node *p=&scene->nodes[old];
        for (size_t i=0;i<p->child_count;i++) if (p->children[i]==(int)node) {
            p->children[i]=p->children[--p->child_count];
            break;
        }
    }
    scene->nodes[node].parent=new_parent;
    if (new_parent>=0) {
        Node *p=&scene->nodes[new_parent];
        p->children[p->child_count++]=(int)node;
    }
    scene->nodes[node].local=next_local;
    scene_update(scene);
    return true;
}

bool scene_detach(Scene *scene,size_t node) {
    if (node>=scene->count || !scene->nodes[node].active) return false;
    if (scene->nodes[node].parent<0) return false;
    return scene_reparent(scene,node,-1);
}

DVec node_axis(const Scene *scene,size_t node,int axis) {
    return xform_axis(scene->nodes[node].world,AXIS[axis]);
}
