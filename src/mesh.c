#include "foundry.h"
#include <stdlib.h>

bool mesh_push(Mesh *mesh,Triangle triangle) {
    if (mesh->count==mesh->capacity) {
        size_t next=mesh->capacity ? mesh->capacity*2 : 16;
        Triangle *faces=realloc(mesh->faces,next*sizeof(*faces));
        if (!faces) return false;
        mesh->faces=faces;
        mesh->capacity=next;
    }
    mesh->faces[mesh->count++]=triangle;
    return true;
}

void mesh_destroy(Mesh *mesh) { free(mesh->faces); *mesh=(Mesh){0}; }
