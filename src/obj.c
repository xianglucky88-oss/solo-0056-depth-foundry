#include "obj_index.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define OBJ_LIMIT 50000

static bool read_face(char *line,const Vec *vertices,size_t count,Mesh *mesh,bool open) {
    size_t index[3];
    char *token=strtok(line," \t\r\n");
    for (int i=0;i<3;i++) {
        if (!token || !obj_index(token,count,&index[i])) return false;
        token=strtok(NULL," \t\r\n");
    }
    if (token || mesh->count>=OBJ_LIMIT) return false;
    return mesh_push_open(mesh,(Triangle){{vertices[index[0]],vertices[index[1]],vertices[index[2]]}},open);
}

static bool material_open(const char *line) {
    const char *p=line+strspn(line," \t");
    char name[128];
    if (sscanf(p,"%127s",name)!=1) return false;
    return strcmp(name,"shadow_open")==0;
}

bool mesh_obj(Mesh *mesh,const char *path) {
    FILE *file=fopen(path,"r");
    if (!file) return false;
    Vec *vertices=malloc(OBJ_LIMIT*sizeof(*vertices));
    size_t count=0;
    bool okay=vertices!=NULL;
    bool open=false;
    char line[2048];
    while (okay && fgets(line,sizeof(line),file)) {
        if (!strchr(line,'\n') && !feof(file)) { okay=false; break; }
        char *comment=strchr(line,'#');
        if (comment) *comment='\0';
        char *p=line+strspn(line," \t");
        if (*p=='v' && (p[1]==' ' || p[1]=='\t')) {
            Vec v;
            okay=count<OBJ_LIMIT && sscanf(p+1,"%f%f%f",&v.x,&v.y,&v.z)==3 && isfinite(v.x) && isfinite(v.y) && isfinite(v.z) && fabsf(v.x)<1e6f && fabsf(v.y)<1e6f && fabsf(v.z)<1e6f;
            if (okay) vertices[count++]=v;
        } else if (*p=='f' && (p[1]==' ' || p[1]=='\t')) {
            okay=read_face(p+1,vertices,count,mesh,open);
        } else if (!strncmp(p,"usemtl",6) && (p[6]==' ' || p[6]=='\t')) {
            open=material_open(p+6);
        }
    }
    okay=okay && !ferror(file) && mesh->count>0;
    fclose(file);
    free(vertices);
    return okay;
}
