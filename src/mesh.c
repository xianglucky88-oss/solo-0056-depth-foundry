#include "foundry.h"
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

static bool vert_push(Mesh *mesh,Vec v) {
    if (mesh->vcount==mesh->vcap) {
        size_t next=mesh->vcap ? mesh->vcap*2 : 64;
        Vec *verts=realloc(mesh->verts,next*sizeof(*verts));
        if (!verts) return false;
        mesh->verts=verts;
        mesh->vcap=next;
    }
    mesh->verts[mesh->vcount++]=v;
    return true;
}

/* 写入刚由 mesh_push 追加的那个面（位于 count-1）的角索引 */
static bool index_set(Mesh *mesh,size_t a,size_t b,size_t c) {
    size_t need=mesh->count*3;
    size_t *index=realloc(mesh->index,need*sizeof(*index));
    if (!index) return false;
    mesh->index=index;
    size_t at=(mesh->count-1)*3;
    index[at+0]=a;
    index[at+1]=b;
    index[at+2]=c;
    return true;
}

bool mesh_indexed(Mesh *mesh,const Vec *verts,size_t vcount,const size_t *index,size_t faces) {
    for (size_t i=0;i<vcount;i++) if (!vert_push(mesh,verts[i])) return false;
    size_t base=mesh->vcount-vcount;
    for (size_t f=0;f<faces;f++) {
        if (!mesh_push(mesh,(Triangle){{verts[index[f*3]],verts[index[f*3+1]],verts[index[f*3+2]]}})) return false;
        if (!index_set(mesh,base+index[f*3],base+index[f*3+1],base+index[f*3+2])) return false;
    }
    return true;
}

typedef struct { uint64_t key; size_t corner; } EdgeSlot;

static uint64_t edge_key(size_t a,size_t b) {
    uint64_t u=(uint64_t)a, v=(uint64_t)b;
    if (u>v) { uint64_t t=u; u=v; v=t; }
    uint64_t key=(u<<32)|v;
    key ^= key >> 33;
    key *= 0xff51afd7ed558ccdULL;
    key ^= key >> 33;
    key *= 0xc4ceb9fe1a85ec53ULL;
    key ^= key >> 33;
    return key;
}

bool mesh_compile(Mesh *mesh) {
    if (!mesh->count) return false;
    /* 没有索引信息时（不应发生），按面顺序补一份逐面索引 */
    if (!mesh->index) {
        mesh->index=malloc(mesh->count*3*sizeof(*mesh->index));
        if (!mesh->index) return false;
        mesh->vcount=mesh->count*3;
        mesh->verts=malloc(mesh->vcount*sizeof(*mesh->verts));
        if (!mesh->verts) return false;
        for (size_t f=0;f<mesh->count;f++)
            for (int k=0;k<3;k++) {
                mesh->index[f*3+k]=f*3+k;
                mesh->verts[f*3+k]=mesh->faces[f].v[k];
            }
    }
    /* 开放寻址表保持约 50% 负载；槽位必须能容纳全部角且为 2 的幂 */
    size_t slots=16;
    while (slots < mesh->count*3*2) slots<<=1;
    EdgeSlot *table=malloc(slots*sizeof(*table));
    if (!table) return false;
    for (size_t i=0;i<slots;i++) table[i]=(EdgeSlot){0,SIZE_MAX};
    mesh->opposite=malloc(mesh->count*3*sizeof(*mesh->opposite));
    if (!mesh->opposite) { free(table); return false; }
    for (size_t i=0;i<mesh->count*3;i++) mesh->opposite[i]=-1;
    mesh->edge_verts=malloc(mesh->count*3*2*sizeof(*mesh->edge_verts));
    if (!mesh->edge_verts) { free(table); return false; }
    mesh->edge_count=0;
    size_t mask=slots-1;
    for (size_t corner=0;corner<mesh->count*3;corner++) {
        /* 角 corner 的出边：从该角顶点到下一个角顶点 */
        size_t a=mesh->index[corner], b=mesh->index[(corner/3)*3+(corner%3+1)%3];
        uint64_t key=edge_key(a,b);
        size_t pos=key&mask;
        while (table[pos].corner!=SIZE_MAX && table[pos].key!=key) pos=(pos+1)&mask;
        if (table[pos].corner==SIZE_MAX) {
            table[pos]=(EdgeSlot){key,corner};
            mesh->edge_verts[mesh->edge_count*2]=a<b?a:b;
            mesh->edge_verts[mesh->edge_count*2+1]=a<b?b:a;
            mesh->edge_count++;
        } else {
            /* 同一条无向边的两个有向半边互为 opposite（出边语义）。
             * 槽位保留不释放，避免打断开放寻址探测链；非流形边的后续命中保持 -1 */
            size_t other=table[pos].corner;
            if (mesh->opposite[other]<0) {
                mesh->opposite[corner]=(int)other;
                mesh->opposite[other]=(int)corner;
            }
        }
    }
    free(table);
    /* 由唯一边建立顶点邻接表：仅共享索引顶点的面才连通，接缝两侧天然断开 */
    size_t *degree=calloc(mesh->vcount,sizeof(*degree));
    size_t *adj=calloc(mesh->edge_count*2,sizeof(*adj));
    size_t *cursor=calloc(mesh->vcount,sizeof(*cursor));
    mesh->component=malloc(mesh->vcount*sizeof(*mesh->component));
    if (!degree || !adj || !cursor || !mesh->component) {
        free(degree); free(adj); free(cursor); return false;
    }
    for (size_t e=0;e<mesh->edge_count;e++) {
        degree[mesh->edge_verts[e*2]]++;
        degree[mesh->edge_verts[e*2+1]]++;
    }
    size_t *offset=malloc((mesh->vcount+1)*sizeof(*offset));
    if (!offset) { free(degree); free(adj); free(cursor); return false; }
    offset[0]=0;
    for (size_t v=0;v<mesh->vcount;v++) offset[v+1]=offset[v]+degree[v];
    for (size_t e=0;e<mesh->edge_count;e++) {
        size_t a=mesh->edge_verts[e*2], b=mesh->edge_verts[e*2+1];
        adj[offset[a]+cursor[a]++]=b;
        adj[offset[b]+cursor[b]++]=a;
    }
    free(cursor);
    for (size_t i=0;i<mesh->vcount;i++) mesh->component[i]=SIZE_MAX;
    size_t *queue=malloc(mesh->vcount*sizeof(*queue));
    if (!queue) { free(degree); free(adj); free(offset); return false; }
    mesh->components=0;
    for (size_t start=0;start<mesh->vcount;start++) {
        if (mesh->component[start]!=SIZE_MAX) continue;
        size_t head=0,tail=0;
        queue[tail++]=start;
        mesh->component[start]=mesh->components;
        while (head<tail) {
            size_t v=queue[head++];
            for (size_t k=offset[v];k<offset[v+1];k++) {
                size_t mate=adj[k];
                if (mesh->component[mate]==SIZE_MAX) {
                    mesh->component[mate]=mesh->components;
                    queue[tail++]=mate;
                }
            }
        }
        mesh->components++;
    }
    free(queue);
    free(degree);
    free(adj);
    free(offset);
    return true;
}

void mesh_destroy(Mesh *mesh) {
    free(mesh->faces);
    free(mesh->verts);
    free(mesh->index);
    free(mesh->opposite);
    free(mesh->edge_verts);
    free(mesh->component);
    *mesh=(Mesh){0};
}
