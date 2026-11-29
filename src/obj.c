#include "obj_index.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define OBJ_LIMIT 50000

static bool read_face(char *line,const Vec *vertices,size_t count,Mesh *mesh,Materials *materials,int material) {
    size_t index[3];
    char *token=strtok(line," \t\r\n");
    for (int i=0;i<3;i++) {
        if (!token || !obj_index(token,count,&index[i])) return false;
        token=strtok(NULL," \t\r\n");
    }
    if (token || mesh->count>=OBJ_LIMIT) return false;
    if (!mesh_push(mesh,(Triangle){{vertices[index[0]],vertices[index[1]],vertices[index[2]]}})) return false;
    if (material<0) material=(int)materials_lookup_or_add(materials,"default");
    return materials_push(materials,(uint8_t)material);
}

bool mesh_obj(Mesh *mesh,Materials *materials,const char *path) {
    FILE *file=fopen(path,"r");
    if (!file) return false;
    Vec *vertices=malloc(OBJ_LIMIT*sizeof(*vertices));
    size_t count=0;
    /* No material exists until the first usemtl directive or the first face. */
    int material=-1;
    bool okay=vertices!=NULL;
    char line[2048];
    while (okay && fgets(line,sizeof(line),file)) {
        char *comment=strchr(line,'#');
        if (comment) *comment='\0';
        /* A truncated line is only an error when it still carries content. */
        if (!strchr(line,'\n') && !feof(file) && line[strspn(line," \t\r\n")]!='\0') { okay=false; break; }
        char *p=line+strspn(line," \t");
        if (*p=='v' && (p[1]==' ' || p[1]=='\t')) {
            Vec v;
            okay=count<OBJ_LIMIT && sscanf(p+1,"%f%f%f",&v.x,&v.y,&v.z)==3 && isfinite(v.x) && isfinite(v.y) && isfinite(v.z) && fabsf(v.x)<1e6f && fabsf(v.y)<1e6f && fabsf(v.z)<1e6f;
            if (okay) vertices[count++]=v;
        } else if (*p=='f' && (p[1]==' ' || p[1]=='\t')) {
            okay=read_face(p+1,vertices,count,mesh,materials,material);
        } else if (strncmp(p,"usemtl",6)==0 && (p[6]==' ' || p[6]=='\t')) {
            char name[MATERIAL_NAME_LIMIT];
            char *start=p+6+strspn(p+6," \t");
            char *end=start+strcspn(start," \t\r\n");
            size_t length=(size_t)(end-start);
            if (length==0) continue;
            if (length>=sizeof(name)) length=sizeof(name)-1;
            memcpy(name,start,length);
            name[length]='\0';
            material=(uint8_t)materials_lookup_or_add(materials,name);
        }
    }
    okay=okay && !ferror(file) && mesh->count>0 && mesh->count==materials->count;
    fclose(file);
    free(vertices);
    return okay;
}