// 边缘检查核心逻辑测试。与运行时下载数据隔离：夹具放在 tests/fixtures。
// 用 `make check` 构建并执行（核心为纯 C17，不依赖 Cocoa）。
#include "foundry.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures=0;
static int checks=0;

#define CHECK(cond,msg) do { \
    checks++; \
    if (cond) { printf("  ok  %s\n",msg); } \
    else { failures++; printf("FAIL  %s (%s:%d)\n",msg,__FILE__,__LINE__); } \
} while (0)

static size_t count_class(Mesh *mesh,EdgeClass c,float deg) {
    mesh_ensure_edges(mesh);
    return edge_count_class(mesh,c,deg);
}

static const char *fixture_dir(void) {
    const char *dir=getenv("DF_FIXTURE_DIR");
    if (dir) return dir;
    return "tests/fixtures";
}

static char fixture_path[256];

static const char *fixture(const char *name) {
    snprintf(fixture_path,sizeof(fixture_path),"%s/%s",fixture_dir(),name);
    return fixture_path;
}

static Mesh load_or_die(const char *name) {
    Mesh mesh={0};
    if (!mesh_obj(&mesh,fixture(name))) { fprintf(stderr,"cannot load %s\n",name); exit(2); }
    return mesh;
}

static void test_flat_diagonal(void) {
    printf("flat quad internal diagonal\n");
    Mesh mesh=load_or_die("flat_quad.obj");
    CHECK(mesh.count==2,"two faces loaded with index data");
    CHECK(mesh.index!=NULL,"faces carry source indices");
    mesh_ensure_edges(&mesh);
    CHECK(mesh.edges.count==5,"quad has four outer edges plus one internal diagonal");
    CHECK(count_class(&mesh,EDGE_BOUNDARY,30)==4,"all four outer edges are boundary/open");
    CHECK(count_class(&mesh,EDGE_SMOOTH,30)==1,"shared coplanar diagonal is a smooth internal edge");
    CHECK(count_class(&mesh,EDGE_CREASE,30)==0,"coplanar internal diagonal is never a crease");
    CHECK(count_class(&mesh,EDGE_CREASE,1)==0,"zero-angle diagonal stays hidden at 1 degree");
    mesh_destroy(&mesh);
}

static void test_broken_seam(void) {
    printf("coincident positions with different source positions\n");
    Mesh mesh=load_or_die("broken_seam.obj");
    CHECK(mesh.count==2,"two coincident faces kept separate");
    mesh_ensure_edges(&mesh);
    CHECK(mesh.edges.count==6,"coincident geometry yields six topologically distinct edges");
    CHECK(count_class(&mesh,EDGE_BOUNDARY,30)==6,"every edge reported as broken/boundary");
    CHECK(count_class(&mesh,EDGE_CREASE,30)==0,"no shared crease across duplicated positions");
    CHECK(count_class(&mesh,EDGE_NONMANIFOLD,30)==0,"no manifold merge between separate sources");
    mesh_destroy(&mesh);
}

static void test_spelling(void) {
    printf("negative and slash index spellings resolve to same source\n");
    Mesh mesh=load_or_die("spelling.obj");
    CHECK(mesh.count==2,"both faces parsed");
    mesh_ensure_edges(&mesh);
    CHECK(mesh.edges.count==5,"spellings share the diagonal edge -> five edges");
    CHECK(count_class(&mesh,EDGE_BOUNDARY,30)==4,"outer edges boundary, diagonal coplanar");
    CHECK(count_class(&mesh,EDGE_SMOOTH,30)==1,"shared diagonal is smooth, not a crease");
    CHECK(count_class(&mesh,EDGE_CREASE,30)==0,"shared diagonal not a crease");
    mesh_destroy(&mesh);
}

static void test_threshold_and_nonmanifold(void) {
    printf("crease threshold and three-face edges\n");
    Mesh fold={0};
    const uint32_t i0[3]={0,1,2};
    const uint32_t i1[3]={0,2,3};
    mesh_index_push(&fold,(Triangle){{{0,0,0},{1,0,0},{0,1,0}}},i0);
    mesh_index_push(&fold,(Triangle){{{0,0,0},{0,1,0},{0,0,1}}},i1);
    mesh_ensure_edges(&fold);
    CHECK(count_class(&fold,EDGE_CREASE,80)==1,"90 degree fold is a crease at 80 degree threshold");
    CHECK(count_class(&fold,EDGE_CREASE,90)==0,"angle must strictly exceed threshold");
    CHECK(count_class(&fold,EDGE_BOUNDARY,80)==4,"four boundary edges plus one crease");

    const uint32_t i2[3]={0,2,4};
    mesh_index_push(&fold,(Triangle){{{0,0,0},{0,1,0},{1,1,1}}},i2);
    fold.edges.built=false;
    mesh_ensure_edges(&fold);
    CHECK(count_class(&fold,EDGE_NONMANIFOLD,30)>=1,"edge shared by three faces is non-manifold");
    CHECK(edge_classify(edge_lookup(&fold.edges,2,0),30)==EDGE_NONMANIFOLD,"lookup regardless of endpoint order");
    mesh_destroy(&fold);
}

static void test_primitives(void) {
    printf("procedural cube and octahedron\n");
    Mesh cube={0}, octa={0}, floor_mesh={0};
    mesh_cube(&cube); mesh_octahedron(&octa); mesh_floor(&floor_mesh);
    mesh_ensure_edges(&cube); mesh_ensure_edges(&octa); mesh_ensure_edges(&floor_mesh);
    CHECK(cube.edges.count==18,"cube: 12 box edges plus 6 coplanar face diagonals");
    CHECK(count_class(&cube,EDGE_BOUNDARY,30)==0,"closed cube has no boundary edges");
    CHECK(count_class(&cube,EDGE_SMOOTH,30)==6,"triangulation diagonals stay smooth");
    CHECK(count_class(&cube,EDGE_CREASE,30)==12,"all cube box edges are 90 degree creases");
    CHECK(count_class(&octa,EDGE_CREASE,30)==12,"octahedron edges are creases at default threshold");
    CHECK(count_class(&octa,EDGE_CREASE,170)==0,"nearly flat threshold removes octahedron creases");
    CHECK(count_class(&floor_mesh,EDGE_SMOOTH,30)==1,"floor diagonal stays flat/smooth");
    CHECK(count_class(&floor_mesh,EDGE_BOUNDARY,30)==4,"floor outer edges are boundary");
    mesh_destroy(&cube); mesh_destroy(&octa); mesh_destroy(&floor_mesh);
}

static bool pixel_is(const Frame *f,int x,int y,Color c) {
    size_t i=((size_t)y*f->width+x)*3;
    return f->rgb[i]==c.r && f->rgb[i+1]==c.g && f->rgb[i+2]==c.b;
}

static long count_pixels(const Frame *f,Color c) {
    long n=0;
    for (size_t i=0;i<(size_t)f->width*f->height;i++)
        if (f->rgb[3*i]==c.r && f->rgb[3*i+1]==c.g && f->rgb[3*i+2]==c.b) n++;
    return n;
}

static void test_render_visibility_and_pick(void) {
    printf("depth-tested edge segments and picking ownership\n");
    Scene scene={0};
    Object *near=&scene.objects[scene.count++];
    *near=(Object){.color={30,30,40},.name="Near",.scale=1,
        .mesh={0},.position={-1.1f,0.05f,1.6f}};
    mesh_index_push(&near->mesh,(Triangle){{{-0.6f,-0.6f,0},{0,0.8f,0},{0.6f,-0.6f,0}}},
        (uint32_t[]){0,1,2});
    Object *far=&scene.objects[scene.count++];
    *far=(Object){.color={160,160,170},.name="Far",.scale=1,
        .mesh={0},.position={0,0.05f,3.2f}};
    mesh_index_push(&far->mesh,(Triangle){{{-1.4f,-0.3f,0},{1.4f,-0.3f,0},{1.4f,0.3f,0}}},
        (uint32_t[]){0,1,2});
    mesh_index_push(&far->mesh,(Triangle){{{-1.4f,-0.3f,0},{1.4f,0.3f,0},{-1.4f,0.3f,0}}},
        (uint32_t[]){0,2,3});

    Frame frame={0};
    if (!frame_init(&frame,320,240)) { fprintf(stderr,"frame init failed\n"); exit(2); }
    Camera camera=orbit(0,0,6.0f,1.6f);
    render(&frame,&scene,camera,BEAUTY,2,true,30);

    Color red=edge_color(EDGE_BOUNDARY);
    CHECK(count_pixels(&frame,red)>0,"boundary edges of selected far object are drawn somewhere");

    bool ownership_intact=true;
    for (int y=0;y<frame.height;y++) for (int x=0;x<frame.width;x++) {
        uint16_t owner=frame.owner[(size_t)y*frame.width+x];
        if (owner!=0 && owner!=1 && owner!=2) ownership_intact=false;
    }
    CHECK(ownership_intact,"edge overlay never writes owner buffer");

    bool red_inside_near=false;
    for (int y=0;y<frame.height;y++) for (int x=0;x<frame.width;x++) {
        if (frame.owner[(size_t)y*frame.width+x]==1 && pixel_is(&frame,x,y,red))
            red_inside_near=true;
    }
    CHECK(!red_inside_near,"occluded edge segments are removed by depth test");

    render(&frame,&scene,camera,BEAUTY,2,false,30);
    CHECK(count_pixels(&frame,red)==0,"inspection disabled produces no edge overlay");
    CHECK(count_pixels(&frame,edge_color(EDGE_CREASE))==0,"no crease overlay when disabled");

    render(&frame,&scene,camera,BEAUTY,2,true,30);
    char ppm_path[256];
    snprintf(ppm_path,sizeof(ppm_path),"%s/export.ppm",fixture_dir());
    CHECK(write_ppm(&frame,ppm_path),"ppm export succeeds");
    FILE *ppm=fopen(ppm_path,"rb");
    unsigned char buf[3];
    bool header_ok=ppm && fread(buf,1,3,ppm)==3 && memcmp(buf,"P6\n",3)==0;
    CHECK(header_ok,"exported image is a readable PPM (overlay included in rgb buffer)");
    if (ppm) fclose(ppm);

    frame_destroy(&frame);
    scene_destroy(&scene);
}

static void test_backface_omitted(void) {
    printf("edges on back-facing surfaces are not drawn\n");
    Scene scene={0};
    /* 正面薄片在 z=0.1 先写入深度；背面薄片在 z=0 与其完全重合，只可能靠检查线显形。 */
    Object *front=&scene.objects[scene.count++];
    *front=(Object){.color={120,120,120},.name="Front",.scale=1,.position={0,0,0},.mesh={0}};
    mesh_index_push(&front->mesh,(Triangle){{{-0.5f,-0.5f,0.1f},{0.5f,-0.5f,0.1f},{0,0.5f,0.1f}}},
        (uint32_t[]){0,1,2});
    Object *back=&scene.objects[scene.count++];
    *back=(Object){.color={90,90,90},.name="Back",.scale=1,.position={0,0,0},.mesh={0}};
    mesh_index_push(&back->mesh,(Triangle){{{-0.5f,-0.5f,0},{0,0.5f,0},{0.5f,-0.5f,0}}},
        (uint32_t[]){0,1,2});
    Frame frame={0};
    frame_init(&frame,160,120);
    Camera camera=orbit(0,0,4.0f,1.6f);

    /* 只选中背面物体：它的面绕序朝 -z，从 +z 相机看整面为背面，不应有任何检查线。 */
    render(&frame,&scene,camera,BEAUTY,2,true,30);
    long overlay=0;
    Color colors[3]={edge_color(EDGE_BOUNDARY),edge_color(EDGE_CREASE),edge_color(EDGE_NONMANIFOLD)};
    for (int c=0;c<3;c++) overlay+=count_pixels(&frame,colors[c]);
    CHECK(overlay==0,"back-facing selected object produces no inspection lines");

    /* 选中正面物体时边界检查线正常出现，确认可见路径仍工作。 */
    render(&frame,&scene,camera,BEAUTY,1,true,30);
    CHECK(count_pixels(&frame,edge_color(EDGE_BOUNDARY))>0,"front-facing boundary edge is visible");
    frame_destroy(&frame);
    scene_destroy(&scene);
}

static void test_near_clipping(void) {
    printf("edges crossing the near plane\n");
    Scene scene={0};
    Object *o=&scene.objects[scene.count++];
    *o=(Object){.color={120,120,120},.name="Close",.scale=1,.position={0,0,0},.mesh={0}};
    mesh_index_push(&o->mesh,(Triangle){{{-0.5f,-0.5f,2.0f},{0.5f,-0.5f,2.0f},{0,0.5f,0.05f}}},
        (uint32_t[]){0,1,2});
    Frame frame={0};
    frame_init(&frame,200,160);
    Camera camera=orbit(0,0,3.0f,1.6f);
    render(&frame,&scene,camera,BEAUTY,1,true,30);
    CHECK(count_pixels(&frame,edge_color(EDGE_BOUNDARY))>0,"near-clipped edge still renders its visible part");
    frame_destroy(&frame);
    scene_destroy(&scene);
}

int main(void) {
    test_flat_diagonal();
    test_broken_seam();
    test_spelling();
    test_threshold_and_nonmanifold();
    test_primitives();
    test_render_visibility_and_pick();
    test_backface_omitted();
    test_near_clipping();
    printf("\n%d checks, %d failures\n",checks,failures);
    return failures ? 1 : 0;
}
