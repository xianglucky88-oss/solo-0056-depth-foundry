#include "foundry.h"
#include <stdlib.h>

bool mesh_push_open(Mesh *mesh,Triangle triangle,bool open) {
    if (mesh->count==mesh->capacity) {
        size_t next=mesh->capacity ? mesh->capacity*2 : 16;
        Triangle *faces=realloc(mesh->faces,next*sizeof(*faces));
        if (!faces) return false;
        bool *marks=realloc(mesh->open,next*sizeof(*marks));
        if (!marks) { mesh->faces=faces; return false; }
        mesh->faces=faces;
        mesh->open=marks;
        mesh->capacity=next;
    }
    mesh->faces[mesh->count]=triangle;
    mesh->open[mesh->count]=open;
    mesh->count++;
    return true;
}

bool mesh_push(Mesh *mesh,Triangle triangle) {
    return mesh_push_open(mesh,triangle,false);
}

void mesh_destroy(Mesh *mesh) {
    free(mesh->faces);
    free(mesh->open);
    *mesh=(Mesh){0};
}
