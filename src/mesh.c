#include "foundry.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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

bool materials_push(Materials *materials,uint8_t material) {
    if (materials->count==materials->capacity) {
        size_t next=materials->capacity ? materials->capacity*2 : 16;
        FaceMeta *faces=realloc(materials->faces,next*sizeof(*faces));
        if (!faces) return false;
        materials->faces=faces;
        materials->capacity=next;
    }
    materials->faces[materials->count++].material=material;
    return true;
}

void materials_destroy(Materials *materials) {
    free(materials->faces);
    *materials=(Materials){0};
}

size_t materials_lookup_or_add(Materials *materials,const char *name) {
    for (size_t i=0;i<materials->name_count;i++) {
        if (strncmp(materials->names[i],name,MATERIAL_NAME_LIMIT-1)==0) return i;
    }
    if (materials->name_count>=OBJECT_MATERIAL_LIMIT) return 0;
    size_t index=materials->name_count++;
    snprintf(materials->names[index],MATERIAL_NAME_LIMIT,"%s",name);
    return index;
}

bool paint_ensure(Paint *paint,size_t face_count) {
    if (paint->capacity>=face_count) {
        paint->count=face_count;
        return true;
    }
    size_t next=paint->capacity ? paint->capacity : 16;
    while (next<face_count) next*=2;
    FacePaint *faces=realloc(paint->faces,next*sizeof(*faces));
    if (!faces) return false;
    for (size_t i=paint->capacity;i<next;i++) faces[i]=(FacePaint){0};
    paint->faces=faces;
    paint->capacity=next;
    paint->count=face_count;
    return true;
}

void paint_destroy(Paint *paint) {
    free(paint->faces);
    *paint=(Paint){0};
}
