#include "foundry.h"
#include <math.h>
#include <stdlib.h>

#define PI 3.14159265358979323846f

static size_t hash_edge(uint32_t a,uint32_t b,size_t slots) {
    uint64_t key=(uint64_t)a*0x9E3779B97F4A7C15ull ^ ((uint64_t)b*0xC2B2AE3D27D4EB4Full);
    return (size_t)(key % slots);
}

static const EdgeInfo *find_slot(const EdgeSet *set,uint32_t a,uint32_t b) {
    if (!set->slots) return NULL;
    size_t start=hash_edge(a,b,set->slots);
    for (size_t probe=0;probe<set->slots;probe++) {
        size_t at=(start+probe)%set->slots;
        int32_t entry=set->slot[at];
        if (entry<0) return NULL;
        const EdgeInfo *candidate=&set->items[entry];
        if (candidate->a==a && candidate->b==b) return candidate;
    }
    return NULL;
}

const EdgeInfo *edge_lookup(const EdgeSet *set,uint32_t a,uint32_t b) {
    if (a>b) { uint32_t t=a; a=b; b=t; }
    return find_slot(set,a,b);
}

static EdgeInfo *insert_edge(EdgeSet *set,uint32_t a,uint32_t b) {
    size_t start=hash_edge(a,b,set->slots);
    for (size_t probe=0;probe<set->slots;probe++) {
        size_t at=(start+probe)%set->slots;
        if (set->slot[at]<0) {
            if (set->count==set->capacity) return NULL;
            size_t id=set->count++;
            set->items[id]=(EdgeInfo){.a=a,.b=b};
            set->slot[at]=(int32_t)id;
            return &set->items[id];
        }
        EdgeInfo *candidate=&set->items[set->slot[at]];
        if (candidate->a==a && candidate->b==b) return candidate;
    }
    return NULL;
}

static void edge_fail(EdgeSet *set) {
    free(set->items);
    free(set->slot);
    *set=(EdgeSet){0};
}

void mesh_ensure_edges(Mesh *mesh) {
    EdgeSet *set=&mesh->edges;
    if (set->built) return;
    size_t edge_capacity=mesh->count*3;
    if (!edge_capacity) { set->built=true; return; }
    size_t slots=edge_capacity*4 + 7;
    set->items=calloc(edge_capacity,sizeof(*set->items));
    set->slot=malloc(slots*sizeof(*set->slot));
    if (!set->items || !set->slot) { edge_fail(set); return; }
    for (size_t i=0;i<slots;i++) set->slot[i]=-1;
    set->capacity=edge_capacity;
    set->slots=slots;

    Vec *normal=malloc(mesh->count*sizeof(*normal));
    bool *degenerate=calloc(mesh->count,sizeof(*degenerate));
    if (!normal || !degenerate) {
        free(normal); free(degenerate); edge_fail(set); return;
    }
    for (size_t f=0;f<mesh->count;f++) {
        normal[f]=face_normal(mesh->faces[f]);
        degenerate[f]=dot(normal[f],normal[f])<1e-12f;
    }

    for (size_t f=0;f<mesh->count;f++) {
        uint32_t idx[3];
        for (int k=0;k<3;k++) {
            uint32_t raw=mesh->index[3*f+k];
            idx[k]=raw==UINT32_MAX ? synthetic_key(f,k) : raw;
        }
        for (int k=0;k<3;k++) {
            uint32_t a=idx[k], b=idx[(k+1)%3];
            if (a>b) { uint32_t t=a; a=b; b=t; }
            EdgeInfo *edge_info=insert_edge(set,a,b);
            if (!edge_info) continue;
            if (edge_info->face_count<4) edge_info->faces[edge_info->face_count]=(uint32_t)f;
            edge_info->face_count++;
            if (edge_info->face_count==2) {
                uint32_t first=edge_info->faces[0];
                edge_info->dot=degenerate[first]||degenerate[f] ? 1.0f
                    : fmaxf(-1.0f,fminf(1.0f,dot(normal[first],normal[f])));
            }
        }
    }
    free(normal);
    free(degenerate);
    set->built=true;
}

EdgeClass edge_classify(const EdgeInfo *info,float crease_degrees) {
    if (!info) return EDGE_BOUNDARY;
    if (info->face_count>=3) return EDGE_NONMANIFOLD;
    if (info->face_count<=1) return EDGE_BOUNDARY;
    float limit=cosf(crease_degrees*PI/180.0f);
    /* 夹角严格超过阈值才算折边；共面（dot≈1）的内部对角线归为平滑边，不点亮。 */
    if (info->dot < limit) return EDGE_CREASE;
    return EDGE_SMOOTH;
}

size_t edge_count_class(const Mesh *mesh,EdgeClass class_id,float crease_degrees) {
    const EdgeSet *set=&mesh->edges;
    if (!set->built) return 0;
    size_t total=0;
    for (size_t i=0;i<set->count;i++)
        if (edge_classify(&set->items[i],crease_degrees)==class_id) total++;
    return total;
}

Color edge_color(EdgeClass class_id) {
    switch (class_id) {
        case EDGE_BOUNDARY:   return (Color){255, 79,  89};  /* 红：断开/边界 */
        case EDGE_CREASE:     return (Color){ 80,220,255};  /* 青：折边 */
        case EDGE_NONMANIFOLD:return (Color){232, 96,255};  /* 品红：三面及以上 */
        default:              return (Color){0,0,0};        /* 平滑内部边不使用颜色 */
    }
}
