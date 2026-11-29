#include "foundry.h"
#include <stdlib.h>
#include <string.h>

bool mesh_push_named(Mesh *mesh,Triangle triangle,const char *group) {
    if (mesh->count==mesh->capacity) {
        size_t next=mesh->capacity ? mesh->capacity*2 : 16;
        Triangle *faces=realloc(mesh->faces,next*sizeof(*faces));
        if (!faces) return false;
        mesh->faces=faces;
        char **groups=realloc(mesh->groups,next*sizeof(*groups));
        if (!groups) return false;
        mesh->groups=groups;
        mesh->capacity=next;
    }
    char *label=NULL;
    if (group) {
        size_t length=strlen(group)+1;
        label=malloc(length);
        if (!label) return false;
        memcpy(label,group,length);
    }
    mesh->faces[mesh->count]=triangle;
    mesh->groups[mesh->count]=label;
    mesh->count++;
    return true;
}

bool mesh_push(Mesh *mesh,Triangle triangle) {
    return mesh_push_named(mesh,triangle,NULL);
}

void mesh_destroy(Mesh *mesh) {
    for (size_t i=0;i<mesh->count;i++) free(mesh->groups[i]);
    free(mesh->groups);
    free(mesh->faces);
    *mesh=(Mesh){0};
}
