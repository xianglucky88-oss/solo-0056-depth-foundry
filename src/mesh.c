#include "foundry.h"
#include <stdlib.h>

static bool grow_faces(Mesh *mesh) {
    if (mesh->count!=mesh->capacity) return true;
    size_t next=mesh->capacity ? mesh->capacity*2 : 16;
    Triangle *faces=realloc(mesh->faces,next*sizeof(*faces));
    if (!faces) return false;
    mesh->faces=faces;
    uint32_t *index=realloc(mesh->index,next*3*sizeof(*index));
    if (!index) return false;
    mesh->index=index;
    mesh->capacity=next;
    return true;
}

bool mesh_push(Mesh *mesh,Triangle triangle) {
    const uint32_t missing[3]={UINT32_MAX,UINT32_MAX,UINT32_MAX};
    return mesh_index_push(mesh,triangle,missing);
}

bool mesh_index_push(Mesh *mesh,Triangle triangle,const uint32_t index[3]) {
    if (!grow_faces(mesh)) return false;
    mesh->faces[mesh->count]=triangle;
    mesh->index[3*mesh->count]=index[0];
    mesh->index[3*mesh->count+1]=index[1];
    mesh->index[3*mesh->count+2]=index[2];
    mesh->count++;
    return true;
}

void mesh_destroy(Mesh *mesh) {
    free(mesh->faces);
    free(mesh->index);
    free(mesh->edges.items);
    free(mesh->edges.slot);
    *mesh=(Mesh){0};
}
