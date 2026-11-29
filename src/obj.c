#include "obj_index.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define OBJ_LIMIT 50000

static bool read_face(char *line,const Vec *vertices,size_t count,Mesh *mesh,const char *group) {
    size_t index[3];
    char *token=strtok(line," \t\r\n");
    for (int i=0;i<3;i++) {
        if (!token || !obj_index(token,count,&index[i])) return false;
        token=strtok(NULL," \t\r\n");
    }
    if (token || mesh->count>=OBJ_LIMIT) return false;
    Triangle triangle={{vertices[index[0]],vertices[index[1]],vertices[index[2]]}};
    return mesh_push_named(mesh,triangle,group);
}

static bool check_group_line(char *line,char **current) {
    char *name=strtok(line+1," \t\r\n");
    char *extra=name ? strtok(NULL," \t\r\n") : NULL;
    free(*current);
    *current=NULL;
    if (!name || extra || strncmp(name,"inspect_",8)!=0) return true;
    size_t length=strlen(name)+1;
    char *copy=malloc(length);
    if (!copy) return false;
    memcpy(copy,name,length);
    *current=copy;
    return true;
}

bool mesh_obj(Mesh *mesh,const char *path) {
    FILE *file=fopen(path,"r");
    if (!file) return false;
    Vec *vertices=malloc(OBJ_LIMIT*sizeof(*vertices));
    size_t count=0;
    bool okay=vertices!=NULL;
    char *group=NULL;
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
            okay=read_face(p+1,vertices,count,mesh,group);
        } else if (*p=='g' && (p[1]=='\0' || p[1]==' ' || p[1]=='\t' || p[1]=='\r' || p[1]=='\n')) {
            free(group);
            group=NULL;
            okay=check_group_line(p,&group);
        }
    }
    okay=okay && !ferror(file) && mesh->count>0;
    free(group);
    fclose(file);
    free(vertices);
    return okay;
}
