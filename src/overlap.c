#include "overlap.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

static float vec_get(Vec v,int axis) {
    return axis==0 ? v.x : axis==1 ? v.y : v.z;
}

static bool push_size(size_t **array,size_t *count,size_t *capacity,size_t value) {
    if (*count==*capacity) {
        size_t next=*capacity ? *capacity*2 : 8;
        size_t *grown=realloc(*array,next*sizeof(*grown));
        if (!grown) return false;
        *array=grown; *capacity=next;
    }
    (*array)[(*count)++]=value;
    return true;
}

static bool push_region(OverlapPlane *group,OverlapRegion region) {
    size_t capacity=group->region_count ? group->region_count*2 : 8;
    OverlapRegion *grown=realloc(group->regions,capacity*sizeof(*grown));
    if (!grown) return false;
    group->regions=grown;
    group->regions[group->region_count++]=region;
    return true;
}

static float polygon_area2(const float p[][2],int count) {
    float sum=0;
    for (int i=0;i<count;i++) {
        const float *a=p[i], *b=p[(i+1)%count];
        sum+=a[0]*b[1]-b[0]*a[1];
    }
    return sum*.5f;
}

static float tri_area2(const float p[3][2]) {
    return (p[1][0]-p[0][0])*(p[2][1]-p[0][1])-(p[2][0]-p[0][0])*(p[1][1]-p[0][1]);
}

/* Triangle/triangle intersection in a common 2D frame.
   Collect every triangle vertex inside the other triangle and every proper
   edge crossing, then take the convex hull. Boundary vertices stay inclusive,
   so reversed winding and shared triangulations are handled without the
   degeneracies of incremental clipping. Output is CCW. */
typedef struct { float x,y; } Point2;

static float side2(const Point2 *a,const Point2 *b,const Point2 *p) {
    return (b->x-a->x)*(p->y-a->y)-(b->y-a->y)*(p->x-a->x);
}

static bool inside_triangle(const Point2 *p,const Point2 tri[3]) {
    for (int i=0;i<3;i++) if (side2(&tri[i],&tri[(i+1)%3],p)<0) return false;
    return true;
}

static bool segment_cross(const Point2 *p0,const Point2 *p1,
                          const Point2 *q0,const Point2 *q1,Point2 *hit) {
    float rx=p1->x-p0->x, ry=p1->y-p0->y;
    float sx=q1->x-q0->x, sy=q1->y-q0->y;
    float denom=rx*sy-ry*sx;
    if (fabsf(denom)<1e-12f) return false;           /* parallel: contacts come from vertices */
    float qpx=q0->x-p0->x, qpy=q0->y-p0->y;
    float t=(qpx*sy-qpy*sx)/denom;
    float u=(qpx*ry-qpy*rx)/denom;
    if (t<0 || t>1 || u<0 || u>1) return false;
    hit->x=p0->x+t*rx; hit->y=p0->y+t*ry;
    return true;
}

static Point2 hull_center;
static int angle_compare(const void *pa,const void *pb) {
    const Point2 *a=pa, *b=pb;
    float va=atan2f(a->y-hull_center.y,a->x-hull_center.x);
    float vb=atan2f(b->y-hull_center.y,b->x-hull_center.x);
    return (va>vb)-(va<vb);
}

static int triangle_intersection(const Point2 a[3],const Point2 b[3],Point2 out[6]) {
    Point2 points[16];
    int count=0;
    for (int i=0;i<3;i++) if (inside_triangle(&a[i],b)) points[count++]=a[i];
    for (int i=0;i<3;i++) if (inside_triangle(&b[i],a)) points[count++]=b[i];
    for (int i=0;i<3;i++) for (int j=0;j<3;j++) {
        Point2 hit;
        if (segment_cross(&a[i],&a[(i+1)%3],&b[j],&b[(j+1)%3],&hit)) points[count++]=hit;
    }
    int unique=0;
    for (int i=0;i<count;i++) {
        bool duplicate=false;
        for (int j=0;j<unique;j++)
            if (fabsf(points[i].x-points[j].x)<=1e-9f && fabsf(points[i].y-points[j].y)<=1e-9f) {
                duplicate=true; break;
            }
        if (!duplicate) points[unique++]=points[i];
    }
    if (unique<3) return unique;
    hull_center=(Point2){0,0};
    for (int i=0;i<unique;i++) { hull_center.x+=points[i].x; hull_center.y+=points[i].y; }
    hull_center.x/=unique; hull_center.y/=unique;
    qsort(points,(size_t)unique,sizeof(Point2),angle_compare);
    int hull=0;
    for (int i=0;i<unique;i++) {
        while (hull>=2 && side2(&out[hull-2],&out[hull-1],&points[i])<=0) hull--;
        out[hull++]=points[i];
    }
    return hull;
}

/* Inclusive point test. The argument tolerance is a distance; dividing each
   edge cross product by its length makes the test scale-independent. */
static bool point_in_polygon(const float p[][2],int count,float x,float y,float distance_eps) {
    for (int i=0;i<count;i++) {
        const float *a=p[i], *b=p[(i+1)%count];
        float cross=(b[0]-a[0])*(y-a[1])-(b[1]-a[1])*(x-a[0]);
        float length=sqrtf((b[0]-a[0])*(b[0]-a[0])+(b[1]-a[1])*(b[1]-a[1]));
        if (cross < -distance_eps*fmaxf(length,1e-12f)) return false;
    }
    return true;
}

typedef struct { float y; int delta; } SpanEvent;

static int event_compare(const void *pa,const void *pb) {
    const SpanEvent *a=pa, *b=pb;
    if (a->y < b->y) return -1;
    if (a->y > b->y) return 1;
    return a->delta - b->delta;          /* openings (+1) before closings (-1) */
}

/* Exact union area (OBJ units squared) where coverage depth is >= 2 inside one
   plane, computed by vertical slab integration over every triangle x-vertex. */
static float plane_union_area(const OverlapPlane *group,const Mesh *mesh) {
    int c0=group->comps[0], c1=group->comps[1];
    size_t n=group->face_count;
    if (n<2) return 0;
    float *xs=malloc(n*3*sizeof(float));
    float (*tris)[3][2]=malloc(n*sizeof(*tris));
    SpanEvent *events=malloc(2*n*sizeof(*events));
    if (!xs || !tris || !events) { free(xs); free(tris); free(events); return -1; }
    int xcount=0;
    for (size_t k=0;k<n;k++) {
        const Triangle *t=&mesh->faces[group->faces[k]];
        for (int j=0;j<3;j++) {
            tris[k][j][0]=vec_get(t->v[j],c0);
            tris[k][j][1]=vec_get(t->v[j],c1);
            xs[xcount++]=tris[k][j][0];
        }
    }
    for (int i=0;i<xcount;i++) for (int j=i+1;j<xcount;j++)
        if (xs[j]<xs[i]) { float tmp=xs[i]; xs[i]=xs[j]; xs[j]=tmp; }

    float area2d=0;
    for (int s=0;s+1<xcount;s++) {
        float x0=xs[s], x1=xs[s+1];
        if (x1-x0<=1e-12f) continue;
        float mid=(x0+x1)*.5f;
        int events_count=0;
        for (size_t k=0;k<n;k++) {
            float yv[2]; int inside=0;
            for (int e=0;e<3 && inside<2;e++) {
                const float *a=tris[k][e], *b=tris[k][(e+1)%3];
                if ((a[0]<=mid)!=(b[0]<=mid))
                    yv[inside++]=a[1]+(b[1]-a[1])*((mid-a[0])/(b[0]-a[0]));
            }
            if (inside==2) {
                events[events_count++]=(SpanEvent){fminf(yv[0],yv[1]),+1};
                events[events_count++]=(SpanEvent){fmaxf(yv[0],yv[1]),-1};
            }
        }
        qsort(events,(size_t)events_count,sizeof(SpanEvent),event_compare);
        int depth=0;
        bool open=false;
        float open_y=0;
        for (int i=0;i<events_count;i++) {
            int before=depth;
            depth+=events[i].delta;
            if (before<2 && depth>=2) { open_y=events[i].y; open=true; }
            else if (before>=2 && depth<2 && open) { area2d+=events[i].y-open_y; open=false; }
        }
    }
    free(xs); free(tris); free(events);
    /* Projecting the plane onto the two kept axes scales area by |n.dropped|. */
    float dropped=vec_get(group->normal,group->axis);
    float scale=fmaxf(1e-10f,fabsf(dropped));
    return fabsf(area2d)/scale;
}

static uint64_t quant_key(Vec n,float d,float span) {
    int qx=(int)lroundf(n.x*1024)+1024;
    int qy=(int)lroundf(n.y*1024)+1024;
    int qz=(int)lroundf(n.z*1024)+1024;
    int qd=(int)lroundf((d/span)*4096)+4096;
    if (qd<0) qd=0;
    if (qd>8191) qd=8191;
    return ((uint64_t)qx<<35)|((uint64_t)qy<<24)|((uint64_t)qz<<13)|(uint64_t)qd;
}

static uint64_t hash64(uint64_t x) {
    x^=x>>33; x*=0xff51afd7ed558ccdULL; x^=x>>33;
    x*=0xc4ceb9fe1a85ec53ULL; x^=x>>33;
    return x;
}

static size_t hash_find(const uint64_t *slots,size_t capacity,uint64_t key) {
    size_t pos=(size_t)(hash64(key)%capacity);
    while (slots[pos]!=UINT64_MAX && slots[pos]!=key) pos=(pos+1)%capacity;
    return pos;
}

static void free_groups(OverlapPlane *groups,size_t count) {
    if (!groups) return;
    for (size_t g=0;g<count;g++) { free(groups[g].faces); free(groups[g].regions); }
    free(groups);
}

bool overlap_analyze(const Mesh *mesh,OverlapReport *report) {
    *report=(OverlapReport){0};
    size_t n=mesh->count;
    report->face_count=n;
    if (n==0) return true;

    Vec low=mesh->faces[0].v[0], high=low;
    for (size_t i=0;i<n;i++) for (int j=0;j<3;j++) {
        Vec v=mesh->faces[i].v[j];
        low=(Vec){fminf(low.x,v.x),fminf(low.y,v.y),fminf(low.z,v.z)};
        high=(Vec){fmaxf(high.x,v.x),fmaxf(high.y,v.y),fmaxf(high.z,v.z)};
    }
    float span=fmaxf(1e-12f,fmaxf(high.x-low.x,fmaxf(high.y-low.y,high.z-low.z)));
    float eps=1e-6f*span;
    float min_len2=1e-18f*span*span;

    Vec *norms=malloc(n*sizeof(*norms));
    float *ds=malloc(n*sizeof(float));
    size_t *active=malloc(n*sizeof(size_t));
    size_t *face_group=malloc(n*sizeof(size_t));
    if (!norms||!ds||!active||!face_group) goto fail_alloc;
    size_t active_count=0;
    for (size_t i=0;i<n;i++) {
        face_group[i]=SIZE_MAX;
        Vec side=cross(subtract(mesh->faces[i].v[1],mesh->faces[i].v[0]),
                       subtract(mesh->faces[i].v[2],mesh->faces[i].v[0]));
        float len2=dot(side,side);
        if (len2<=min_len2) { norms[i]=(Vec){0,0,0}; ds[i]=0; continue; }
        Vec nn=scale(side,1/sqrtf(len2));
        float dd=dot(nn,mesh->faces[i].v[0]);
        if (nn.x<0 || (nn.x==0 && (nn.y<0 || (nn.y==0 && nn.z<0)))) { nn=scale(nn,-1); dd=-dd; }
        norms[i]=nn; ds[i]=dd;
        active[active_count++]=i;
    }

    /* Phase 1: hash buckets on the quantized plane signature (neighborhood lookup). */
    size_t capacity=8;
    while (capacity<active_count*2+1) capacity*=2;
    uint64_t *slots=malloc(capacity*sizeof(*slots));
    size_t *slot_group=malloc(capacity*sizeof(*slot_group));
    if (!slots||!slot_group) { free(slots); free(slot_group); goto fail_alloc; }
    for (size_t i=0;i<capacity;i++) slots[i]=UINT64_MAX;
    size_t rough_count=0;
    for (size_t k=0;k<active_count;k++) {
        size_t face=active[k];
        uint64_t center=quant_key(norms[face],ds[face],span);
        size_t chosen=SIZE_MAX;
        int qx=(int)((center>>35)&2047)-1024, qy=(int)((center>>24)&2047)-1024;
        int qz=(int)((center>>13)&2047)-1024, qd=(int)(center&8191)-4096;
        for (int dx=-1;dx<=1 && chosen==SIZE_MAX;dx++)
          for (int dy=-1;dy<=1 && chosen==SIZE_MAX;dy++)
            for (int dz=-1;dz<=1 && chosen==SIZE_MAX;dz++)
              for (int dd=-1;dd<=1 && chosen==SIZE_MAX;dd++) {
                int nx=qx+dx+1024, ny=qy+dy+1024, nz=qz+dz+1024, nd=qd+dd+4096;
                if (nx<0||nx>2047||ny<0||ny>2047||nz<0||nz>2047||nd<0||nd>8191) continue;
                uint64_t key=((uint64_t)nx<<35)|((uint64_t)ny<<24)|((uint64_t)nz<<13)|(uint64_t)nd;
                size_t pos=hash_find(slots,capacity,key);
                if (slots[pos]!=UINT64_MAX) chosen=slot_group[pos];
              }
        if (chosen==SIZE_MAX) {
            size_t pos=hash_find(slots,capacity,center);
            slots[pos]=center;
            chosen=rough_count++;
            slot_group[pos]=chosen;
        }
        face_group[face]=chosen;
    }
    free(slots); free(slot_group);

    /* Phase 2: split buckets that quantization merged by exact plane equations. */
    size_t group_count=0;
    for (size_t g=0;g<rough_count;g++) {
        size_t rep=SIZE_MAX;
        for (size_t k=0;k<active_count;k++) if (face_group[active[k]]==g) { rep=active[k]; break; }
        if (rep==SIZE_MAX) continue;
        Vec rn=norms[rep]; float rd=ds[rep];
        size_t *subgroup=NULL, sub_count=0, sub_cap=0;
        size_t *remain=NULL, remain_count=0, remain_cap=0;
        for (size_t k=0;k<active_count;k++) {
            size_t face=active[k];
            if (face_group[face]!=g) continue;
            bool coplanar=fabsf(norms[face].x-rn.x)<=1e-6f && fabsf(norms[face].y-rn.y)<=1e-6f &&
                          fabsf(norms[face].z-rn.z)<=1e-6f && fabsf(ds[face]-rd)<=eps;
            if (coplanar) {
                if (!push_size(&subgroup,&sub_count,&sub_cap,face)) { free(subgroup); free(remain); goto fail_alloc; }
            } else {
                if (!push_size(&remain,&remain_count,&remain_cap,face)) { free(subgroup); free(remain); goto fail_alloc; }
            }
        }
        for (size_t i=0;i<sub_count;i++) face_group[subgroup[i]]=group_count;
        group_count++;
        free(subgroup);
        while (remain_count) {
            size_t pivot=remain[0];
            Vec pn=norms[pivot]; float pd=ds[pivot];
            size_t *members=NULL, members_count=0, members_cap=0;
            size_t next_remain=0;
            for (size_t i=0;i<remain_count;i++) {
                size_t face=remain[i];
                bool coplanar=fabsf(norms[face].x-pn.x)<=1e-6f && fabsf(norms[face].y-pn.y)<=1e-6f &&
                              fabsf(norms[face].z-pn.z)<=1e-6f && fabsf(ds[face]-pd)<=eps;
                if (coplanar) {
                    if (!push_size(&members,&members_count,&members_cap,face)) { free(members); free(remain); goto fail_alloc; }
                } else remain[next_remain++]=face;
            }
            remain_count=next_remain;
            for (size_t i=0;i<members_count;i++) face_group[members[i]]=group_count;
            group_count++;
            free(members);
        }
        free(remain);
    }

    OverlapPlane *groups=calloc(group_count,sizeof(*groups));
    if (!groups) goto fail_alloc;
    for (size_t g=0;g<group_count;g++) {
        size_t cap=0;
        for (size_t k=0;k<active_count;k++) {
            size_t face=active[k];
            if (face_group[face]!=g) continue;
            if (!groups[g].faces) groups[g].normal=norms[face], groups[g].plane_d=ds[face];
            if (!push_size(&groups[g].faces,&groups[g].face_count,&cap,face)) goto fail_groups;
        }
    }

    /* Phase 3: exact pairwise triangle intersections inside each plane. */
    for (size_t g=0;g<group_count;g++) {
        OverlapPlane *grp=&groups[g];
        Vec nn=grp->normal;
        int axis=fabsf(nn.x)>=fabsf(nn.y) && fabsf(nn.x)>=fabsf(nn.z) ? 0
               : fabsf(nn.y)>=fabsf(nn.z) ? 1 : 2;
        grp->axis=axis;
        grp->comps[0]=(axis+1)%3;
        grp->comps[1]=(axis+2)%3;
        for (size_t ai=0;ai<grp->face_count;ai++) {
            size_t ia=grp->faces[ai];
            const Triangle *ta=&mesh->faces[ia];
            Point2 pa[3];
            for (int j=0;j<3;j++) { pa[j].x=vec_get(ta->v[j],grp->comps[0]); pa[j].y=vec_get(ta->v[j],grp->comps[1]); }
            if (tri_area2((const float (*)[2])pa)<0) {
                Point2 tmp=pa[1]; pa[1]=pa[2]; pa[2]=tmp;
            }
            for (size_t bi=ai+1;bi<grp->face_count;bi++) {
                size_t ib=grp->faces[bi];
                const Triangle *tb=&mesh->faces[ib];
                Point2 pb[3];
                for (int j=0;j<3;j++) { pb[j].x=vec_get(tb->v[j],grp->comps[0]); pb[j].y=vec_get(tb->v[j],grp->comps[1]); }
                if (tri_area2((const float (*)[2])pb)<0) {
                    Point2 tmp=pb[1]; pb[1]=pb[2]; pb[2]=tmp;
                }
                Point2 hull[6];
                int count=triangle_intersection(pa,pb,hull);
                if (count<3) continue;
                float inter2=fabsf(polygon_area2((const float (*)[2])hull,count));
                float dropped=vec_get(nn,axis);
                float scale=fmaxf(1e-10f,fabsf(dropped));
                float inter3=inter2/scale;
                if (inter3<=1e-9f*span*span) continue;
                OverlapRegion region={.face_a=ai,.face_b=bi,.count=count};
                memcpy(region.point,hull,sizeof(region.point));
                if (!push_region(grp,region)) goto fail_groups;
            }
        }
        float union_area=plane_union_area(grp,mesh);
        if (union_area<0) goto fail_groups;
        grp->union_area=union_area;
    }

    report->planes=groups;
    report->plane_count=group_count;
    report->face_group=face_group;
    report->active_faces=active_count;
    report->scale=span;
    report->total_area=0;
    for (size_t g=0;g<group_count;g++) report->total_area+=groups[g].union_area;
    free(norms); free(ds); free(active);
    return true;

fail_groups:
    free_groups(groups,group_count);
fail_alloc:
    free(norms); free(ds); free(active); free(face_group);
    *report=(OverlapReport){0};
    return false;
}

void overlap_destroy(OverlapReport *report) {
    free_groups(report->planes,report->plane_count);
    free(report->face_group);
    *report=(OverlapReport){0};
}

/* Whether the given mesh face covers a point in the plane's 2D frame (inclusive).
   Winding-independent: a covered point lies on one consistent side of all edges. */
static bool face_covers_point(const Mesh *mesh,const OverlapPlane *grp,
                              size_t face,float px,float py,float eps) {
    const Triangle *t=&mesh->faces[face];
    Point2 tri[3];
    for (int j=0;j<3;j++) {
        tri[j].x=vec_get(t->v[j],grp->comps[0]);
        tri[j].y=vec_get(t->v[j],grp->comps[1]);
    }
    Point2 p={px,py};
    bool has_positive=false, has_negative=false;
    for (int i=0;i<3;i++) {
        float cross=side2(&tri[i],&tri[(i+1)%3],&p);
        float dx=tri[(i+1)%3].x-tri[i].x, dy=tri[(i+1)%3].y-tri[i].y;
        float length=sqrtf(dx*dx+dy*dy);
        if (cross > eps*fmaxf(length,1e-12f)) has_positive=true;
        else if (cross < -eps*fmaxf(length,1e-12f)) has_negative=true;
    }
    return !(has_positive && has_negative);
}

size_t overlap_query(const OverlapReport *report,const Mesh *mesh,size_t visible_face,
                     Vec local_point,size_t *out_faces,size_t capacity) {
    if (visible_face>=report->face_count) return 0;
    size_t gid=report->face_group[visible_face];
    if (gid==SIZE_MAX) return 0;
    const OverlapPlane *grp=&report->planes[gid];
    float tol_linear=1e-6f*report->scale;
    if (fabsf(dot(grp->normal,local_point)-grp->plane_d)>tol_linear) return 0;
    float px=vec_get(local_point,grp->comps[0]);
    float py=vec_get(local_point,grp->comps[1]);
    /* The surface actually under the pixel must itself cover this landing point. */
    if (!face_covers_point(mesh,grp,visible_face,px,py,tol_linear)) return 0;
    bool visible_participates=false;
    size_t *seen=malloc(grp->face_count*sizeof(*seen)+1);
    if (!seen) return 0;
    size_t seen_count=0;
    for (size_t r=0;r<grp->region_count;r++) {
        const OverlapRegion *region=&grp->regions[r];
        if (!point_in_polygon(region->point,region->count,px,py,tol_linear)) continue;
        size_t pair[2]={grp->faces[region->face_a],grp->faces[region->face_b]};
        visible_participates=true;
        for (int k=0;k<2;k++) {
            size_t face=pair[k];
            bool duplicate=false;
            for (size_t i=0;i<seen_count;i++) if (seen[i]==face) { duplicate=true; break; }
            if (!duplicate) seen[seen_count++]=face;
        }
    }
    size_t count=0;
    if (visible_participates) {
        for (size_t i=0;i<seen_count && count<capacity;i++) {
            size_t min_index=i;
            for (size_t j=i+1;j<seen_count;j++) if (seen[j]<seen[min_index]) min_index=j;
            size_t tmp=seen[i]; seen[i]=seen[min_index]; seen[min_index]=tmp;
            out_faces[count++]=seen[i];
        }
    }
    free(seen);
    return count;
}
