#include "foundry.h"
#include "overlap.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static int failures=0;
static void check(bool condition,const char *name) {
    printf("%s  %s\n", condition?"PASS":"FAIL", name);
    if (!condition) failures++;
}

static Triangle tri(float x0,float y0,float x1,float y1,float x2,float y2) {
    return (Triangle){{{x0,y0,0},{x1,y1,0},{x2,y2,0}}};
}

static Mesh *current_mesh;
static size_t query_at(const OverlapReport *r,size_t face,float x,float y,size_t *out,size_t cap) {
    return overlap_query(r,current_mesh,face,(Vec){x,y,0},out,cap);
}

static void test_identical_reversed(void) {
    Mesh mesh={0}; current_mesh=&mesh;
    mesh_push(&mesh,tri(0,0,1,0,0,1));
    mesh_push(&mesh,tri(0,1,1,0,0,0));          /* same plane, reversed winding */
    OverlapReport r;
    bool ok=overlap_analyze(&mesh,&r);
    check(ok,"identical/reversed: analyze");
    check(fabsf(r.total_area-.5f)<1e-5f,"identical/reversed: area 0.5 once");
    check(r.plane_count==1 && r.planes[0].region_count==1,"identical/reversed: one region");
    size_t faces[8];
    size_t n=query_at(&r,0,.25f,.25f,faces,8);
    check(n==2 && faces[0]==0 && faces[1]==1,"identical/reversed: both faces listed in f order");
    n=query_at(&r,0,.9f,.9f,faces,8);
    check(n==0,"identical/reversed: outside overlap -> empty");
    n=query_at(&r,0,.5f,.5f,faces,8);           /* on the hypotenuse boundary */
    check(n==2,"identical/reversed: boundary point participates");
    overlap_destroy(&r); mesh_destroy(&mesh);
}

static void test_split(void) {
    Mesh mesh={0}; current_mesh=&mesh;
    mesh_push(&mesh,tri(0,0,2,0,0,2));          /* big triangle area 2 */
    mesh_push(&mesh,tri(0,0,2,0,1,1));          /* lower split piece area 1 */
    mesh_push(&mesh,tri(0,0,1,1,0,2));          /* upper split piece area 1 */
    OverlapReport r;
    overlap_analyze(&mesh,&r);
    check(fabsf(r.total_area-2.f)<1e-5f,"split: whole big triangle covered, area 2");
    size_t faces[8];
    size_t n=query_at(&r,0,.5f,.5f,faces,8);
    check(n==3 && faces[0]==0 && faces[1]==1 && faces[2]==2,"split: three source faces at interior");
    n=query_at(&r,1,.5f,.5f,faces,8);
    check(n==3,"split: query from either participating face");
    overlap_destroy(&r); mesh_destroy(&mesh);
}

static void test_triple_stack(void) {
    Mesh mesh={0}; current_mesh=&mesh;
    mesh_push(&mesh,tri(0,0,1,0,0,1));
    mesh_push(&mesh,tri(0,0,1,0,0,1));
    mesh_push(&mesh,tri(0,0,1,0,0,1));          /* three copies: area counted once */
    OverlapReport r;
    overlap_analyze(&mesh,&r);
    check(fabsf(r.total_area-.5f)<1e-5f,"triple stack: 0.5 counted once");
    check(r.planes[0].region_count==3,"triple stack: three pair regions");
    size_t faces[8];
    size_t n=query_at(&r,2,.2f,.2f,faces,8);
    check(n==3 && faces[0]==0 && faces[1]==1 && faces[2]==2,"triple stack: all three listed in order");
    overlap_destroy(&r); mesh_destroy(&mesh);
}

static void test_contacts(void) {
    Mesh mesh={0}; current_mesh=&mesh;
    mesh_push(&mesh,tri(0,0,1,0,0,1));
    mesh_push(&mesh,tri(1,0,2,0,1,1));          /* shared edge only */
    mesh_push(&mesh,(Triangle){{{0,0,0},{0,0,0},{1,1,0}}}); /* zero area */
    mesh_push(&mesh,(Triangle){{{3,3,0},{3,3,0},{3,3,0}}});/* zero area point */
    OverlapReport r;
    overlap_analyze(&mesh,&r);
    check(r.total_area==0,"edge contact + zero-area faces: no overlap area");
    check(r.active_faces==2,"edge contact: zero-area faces excluded");
    size_t faces[8];
    check(query_at(&r,0,1,0,faces,8)==0,"edge contact: shared edge point not an overlap");
    overlap_destroy(&r); mesh_destroy(&mesh);
}

static void test_crossing_planes(void) {
    Mesh mesh={0}; current_mesh=&mesh;
    mesh_push(&mesh,(Triangle){{{-1,0,-1},{1,0,-1},{0,0,1}}});      /* z-plane y=0... actually plane y=0 */
    mesh_push(&mesh,(Triangle){{{0,-1,-1},{0,1,-1},{0,0,1}}});      /* plane x=0, crosses through */
    OverlapReport r;
    overlap_analyze(&mesh,&r);
    check(r.total_area==0,"crossing non-coplanar faces: no overlap");
    check(r.plane_count==2,"crossing faces: distinct planes");
    overlap_destroy(&r); mesh_destroy(&mesh);
}

static void test_parallel_separate(void) {
    Mesh mesh={0}; current_mesh=&mesh;
    Triangle a=tri(0,0,1,0,0,1);
    Triangle b=tri(0,0,1,0,0,1);
    for (int i=0;i<3;i++) b.v[i].z=.01f;        /* parallel planes, close but separate */
    mesh_push(&mesh,a); mesh_push(&mesh,b);
    OverlapReport r;
    overlap_analyze(&mesh,&r);
    check(r.total_area==0 && r.plane_count==2,"parallel separate planes: no overlap");
    overlap_destroy(&r); mesh_destroy(&mesh);
}

static void test_partial(void) {
    Mesh mesh={0}; current_mesh=&mesh;
    mesh_push(&mesh,tri(0,0,2,0,0,2));
    mesh_push(&mesh,tri(1,0,3,0,1,2));          /* overlap triangle (1,0)(2,0)(1,1) area .5 */
    OverlapReport r;
    overlap_analyze(&mesh,&r);
    check(fabsf(r.total_area-.5f)<1e-5f,"partial overlap: area .5");
    size_t faces[8];
    check(query_at(&r,0,1.5f,.25f,faces,8)==2,"partial overlap: interior lists both");
    check(query_at(&r,0,.2f,.2f,faces,8)==0,"partial overlap: non-overlap part empty");
    check(query_at(&r,0,1,0,faces,8)==2,"partial overlap: overlap vertex on boundary counts");
    overlap_destroy(&r); mesh_destroy(&mesh);
}

static void test_distinct_indices(void) {
    /* Same geometry as identical/reversed but coordinates duplicated under
       different vertex numbers, assembled through an OBJ file. */
    const char *path="/tmp/overlap_test/distinct.obj";
    FILE *f=fopen(path,"w");
    fprintf(f,
        "v 0 0 0\nv 1 0 0\nv 0 1 0\n"
        "v 0 0 0\nv 1 0 0\nv 0 1 0\n"
        "f 1 2 3\nf 6 5 4\n");                 /* reversed, separate indices */
    fclose(f);
    Mesh mesh={0}; current_mesh=&mesh;
    bool loaded=mesh_obj(&mesh,path);
    check(loaded,"distinct indices: OBJ loaded");
    OverlapReport r;
    overlap_analyze(&mesh,&r);
    check(fabsf(r.total_area-.5f)<1e-5f,"distinct indices: overlap found regardless of numbering");
    size_t faces[8];
    size_t n=query_at(&r,0,.3f,.3f,faces,8);
    check(n==2 && faces[0]==0 && faces[1]==1,"distinct indices: f lines 1,2 (0-based 0,1)");
    overlap_destroy(&r); mesh_destroy(&mesh);
}

static void test_tilted_plane(void) {
    /* Coplanar triangles on a tilted plane; check 2D->3D area scaling. */
    Mesh mesh={0}; current_mesh=&mesh;
    Triangle a={{{0,0,0},{1,0,1},{0,1,1}}};
    Triangle b={{{0,0,0},{1,0,1},{0,1,1}}};    /* duplicate */
    mesh_push(&mesh,a); mesh_push(&mesh,b);
    OverlapReport r;
    overlap_analyze(&mesh,&r);
    Vec side=cross(subtract(a.v[1],a.v[0]),subtract(a.v[2],a.v[0]));
    float expected=.5f*sqrtf(dot(side,side));
    check(fabsf(r.total_area-expected)<1e-5f,"tilted plane: 3D area scaling correct");
    /* point at centroid */
    Vec c={(a.v[0].x+a.v[1].x+a.v[2].x)/3,(a.v[0].y+a.v[1].y+a.v[2].y)/3,
           (a.v[0].z+a.v[1].z+a.v[2].z)/3};
    size_t faces[8];
    check(overlap_query(&r,current_mesh,0,c,faces,8)==2,"tilted plane: centroid participates");
    overlap_destroy(&r); mesh_destroy(&mesh);
}

int main(void) {
    test_identical_reversed();
    test_split();
    test_triple_stack();
    test_contacts();
    test_crossing_planes();
    test_parallel_separate();
    test_partial();
    test_distinct_indices();
    test_tilted_plane();
    printf(failures ? "\n%d FAILURE(S)\n" : "\nALL TESTS PASSED\n", failures);
    return failures?1:0;
}
