#include "obj_index.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define OBJ_LIMIT 50000

static bool read_face(char *line,size_t vcount,Mesh *mesh,Vec **verts,size_t **index,size_t *icap) {
    size_t corner[3];
    char *token=strtok(line," \t\r\n");
    for (int i=0;i<3;i++) {
        if (!token || !obj_index(token,vcount,&corner[i])) return false;
        token=strtok(NULL," \t\r\n");
    }
    if (token || mesh->count>=OBJ_LIMIT) return false;
    size_t need=(mesh->count+1)*3;
    if (need>*icap) {
        size_t next=*icap ? *icap*2 : 64;
        size_t *grown=realloc(*index,next*sizeof(**index));
        if (!grown) return false;
        *index=grown; *icap=next;
    }
    Vec a=(*verts)[corner[0]], b=(*verts)[corner[1]], c=(*verts)[corner[2]];
    size_t at=mesh->count;
    if (!mesh_push(mesh,(Triangle){{a,b,c}})) return false;
    (*index)[at*3+0]=corner[0];
    (*index)[at*3+1]=corner[1];
    (*index)[at*3+2]=corner[2];
    return true;
}

bool mesh_obj(Mesh *mesh,const char *path) {
    FILE *file=fopen(path,"r");
    if (!file) return false;
    size_t vcap=64;
    Vec *verts=malloc(vcap*sizeof(*verts));
    size_t vcount=0;
    size_t icap=64;
    size_t *index=malloc(icap*sizeof(*index));
    bool okay=verts!=NULL && index!=NULL;
    char line[2048];
    while (okay && fgets(line,sizeof(line),file)) {
        if (!strchr(line,'\n') && !feof(file)) { okay=false; break; }
        char *comment=strchr(line,'#');
        if (comment) *comment='\0';
        char *p=line+strspn(line," \t");
        if (*p=='v' && (p[1]==' ' || p[1]=='\t')) {
            Vec v;
            okay=vcount<OBJ_LIMIT && sscanf(p+1,"%f%f%f",&v.x,&v.y,&v.z)==3
                && isfinite(v.x) && isfinite(v.y) && isfinite(v.z)
                && fabsf(v.x)<1e6f && fabsf(v.y)<1e6f && fabsf(v.z)<1e6f;
            if (okay) {
                if (vcount==vcap) {
                    vcap*=2;
                    Vec *grown=realloc(verts,vcap*sizeof(*verts));
                    if (!grown) { okay=false; break; }
                    verts=grown;
                }
                verts[vcount++]=v;
            }
        } else if (*p=='f' && (p[1]==' ' || p[1]=='\t')) {
            okay=read_face(p+1,vcount,mesh,&verts,&index,&icap);
        }
    }
    if (okay) {
        okay=!ferror(file) && mesh->count>0;
        if (okay) {
            mesh->verts=verts; mesh->vcount=vcount; mesh->vcap=vcap;
            mesh->index=index;
            okay=mesh_compile(mesh);
        }
    }
    if (!okay) {
        free(verts);
        free(index);
    }
    fclose(file);
    return okay;
}
