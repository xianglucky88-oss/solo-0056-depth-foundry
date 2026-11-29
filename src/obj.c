#include "obj_index.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define OBJ_LIMIT 50000

static bool read_face(char *line,const Vec *vertices,size_t count,Mesh *mesh) {
    uint32_t index[3];
    size_t position[3];
    char *token=strtok(line," \t\r\n");
    for (int i=0;i<3;i++) {
        if (!token || !obj_index(token,count,&position[i])) return false;
        index[i]=(uint32_t)position[i];
        token=strtok(NULL," \t\r\n");
    }
    if (token || mesh->count>=OBJ_LIMIT) return false;
    return mesh_index_push(mesh,(Triangle){{vertices[position[0]],vertices[position[1]],vertices[position[2]]}},index);
}

bool mesh_obj(Mesh *mesh,const char *path) {
    FILE *file=fopen(path,"r");
    if (!file) return false;
    Vec *vertices=malloc(OBJ_LIMIT*sizeof(*vertices));
    size_t count=0;
    bool okay=vertices!=NULL;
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
        } else if (*p=='f' && (p[1]==' ' || p[1]=='\t')) okay=read_face(p+1,vertices,count,mesh);
    }
    okay=okay && !ferror(file) && mesh->count>0;
    fclose(file);
    free(vertices);
    return okay;
}
