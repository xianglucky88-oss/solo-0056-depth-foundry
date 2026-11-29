#include "foundry.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define ANCHOR_PAIR_LIMIT 32

static char *dup_string(const char *text) {
    size_t length=strlen(text)+1;
    char *copy=malloc(length);
    if (copy) memcpy(copy,text,length);
    return copy;
}

Compare *compare_open(const char *base_path,const char *revised_path) {
    Compare *compare=calloc(1,sizeof(*compare));
    if (!compare) return NULL;
    compare->rigid=rigid_identity();
    if (!mesh_obj(&compare->base_mesh,base_path) || !mesh_obj(&compare->revised_mesh,revised_path)) goto fail;
    compare->base_path=dup_string(base_path);
    compare->revised_path=dup_string(revised_path);
    if (!compare->base_path || !compare->revised_path) goto fail;
    /* 同一长度单位：以基准包围球半径为取景与默认容差的尺度 */
    compare->base_target=mesh_center(&compare->base_mesh);
    compare->revised_target=mesh_center(&compare->revised_mesh);
    float base_radius=mesh_span(&compare->base_mesh,compare->base_target);
    float revised_radius=mesh_span(&compare->revised_mesh,compare->revised_target);
    compare->orbit_radius=fmaxf(base_radius,revised_radius)*2.2f;
    compare->fit_span=base_radius*2;
    compare->locate_tolerance=compare->fit_span*0.01f;
    compare->depth_tolerance=compare->fit_span*0.005f;
    compare->base_yaw=compare->revised_yaw=compare->proof_yaw=.4f;
    compare->base_pitch=compare->revised_pitch=compare->proof_pitch=.3f;
    compare->base_zoom=compare->revised_zoom=compare->proof_zoom=1;
    compare->proof_target=compare->base_target;
    compare->width=760;
    compare->height=480;
    return compare;
fail:
    mesh_destroy(&compare->base_mesh);
    mesh_destroy(&compare->revised_mesh);
    free(compare->base_path);
    free(compare->revised_path);
    free(compare);
    return NULL;
}

void compare_close(Compare *compare) {
    if (!compare) return;
    mesh_destroy(&compare->base_mesh);
    mesh_destroy(&compare->revised_mesh);
    free(compare->base_path);
    free(compare->revised_path);
    free(compare);
}

Camera compare_calib_camera(const Compare *compare,int side) {
    if (side==0) return ortho_camera(compare->base_target,compare->base_yaw,compare->base_pitch,
                                     compare->orbit_radius,compare->base_zoom);
    return ortho_camera(compare->revised_target,compare->revised_yaw,compare->revised_pitch,
                        compare->orbit_radius,compare->revised_zoom);
}

RayHit compare_pick(const Compare *compare,int side,int x,int y,int viewport_width,int viewport_height) {
    Camera camera=compare_calib_camera(compare,side);
    float ndc_x=((float)x+.5f)/viewport_width*2-1;
    float ndc_y=1-((float)y+.5f)/viewport_height*2;
    float aspect=(float)viewport_width/viewport_height;
    if (side==0) return ortho_pick(&compare->base_mesh,NULL,camera,ndc_x,ndc_y,aspect);
    /* 改版定位点取在它自身文件坐标上，跟随改版模型 */
    RayHit hit=ortho_pick(&compare->revised_mesh,&compare->rigid,camera,ndc_x,ndc_y,aspect);
    if (hit.hit) {
        Rigid inverse=rigid_inverse(&compare->rigid);
        hit.point=rigid_apply(&inverse,hit.point);
    }
    return hit;
}

AlignStatus compare_confirm(Compare *compare) {
    /* 只有两边都点过的完整对才参与配准；悬空的半个定位点忽略 */
    AnchorPair complete[ANCHOR_PAIR_LIMIT];
    size_t count=0;
    for (size_t i=0;i<compare->pair_count;i++)
        if (compare->pairs[i].have_base && compare->pairs[i].have_revised)
            complete[count++]=compare->pairs[i];
    AlignResult result=rigid_align(complete,count,compare->locate_tolerance);
    if (result.status==ALIGN_OK) {
        compare->rigid=result.rigid;
        compare->aligned=true;
    }
    /* 任何失败情形：不动 compare->rigid，此前生效的对齐保持不变 */
    compare->last_status=result.status;
    compare->last_max_distance=result.max_distance;
    compare->last_over_pair=result.over_pair;
    return result.status;
}

bool compare_pop_pair(Compare *compare) {
    if (compare->pair_count==0) return false;
    compare->pairs[--compare->pair_count]=(AnchorPair){0};
    return true;
}

size_t compare_complete_pairs(const Compare *compare) {
    size_t count=0;
    for (size_t i=0;i<compare->pair_count;i++)
        if (compare->pairs[i].have_base && compare->pairs[i].have_revised) count++;
    return count;
}

/* ---------- 校准取景渲染（线性深度的正交栅格化） ---------- */

typedef struct { float x,y,z; } OVertex;

static float ortho_edge(const OVertex a,const OVertex b,float x,float y) {
    return (b.x-a.x)*(y-a.y)-(b.y-a.y)*(x-a.x);
}

static OVertex ortho_project(const Frame *frame,Camera camera,Vec p) {
    float half_height=camera.fit_radius/camera.zoom;
    float half_width=half_height*frame->width/frame->height;
    return (OVertex){
        frame->width*.5f+(p.x/half_width)*(frame->width*.5f),
        frame->height*.5f-(p.y/half_height)*(frame->height*.5f),
        p.z
    };
}

static void ortho_raster(Frame *frame,const OVertex v[3],Color color,uint16_t id) {
    float area=ortho_edge(v[0],v[1],v[2].x,v[2].y);
    if (fabsf(area)<1e-7f) return;
    for (int k=0;k<3;k++) if (!isfinite(v[k].x) || !isfinite(v[k].y) || !isfinite(v[k].z)) return;
    float min_x=fmaxf(0,floorf(fminf(v[0].x,fminf(v[1].x,v[2].x))));
    float max_x=fminf(frame->width-1,ceilf(fmaxf(v[0].x,fmaxf(v[1].x,v[2].x))));
    float min_y=fmaxf(0,floorf(fminf(v[0].y,fminf(v[1].y,v[2].y))));
    float max_y=fminf(frame->height-1,ceilf(fmaxf(v[0].y,fmaxf(v[1].y,v[2].y))));
    if (min_x>max_x || min_y>max_y) return;
    for (int y=(int)min_y;y<=(int)max_y;y++) for (int x=(int)min_x;x<=(int)max_x;x++) {
        float px=x+.5f, py=y+.5f;
        float a=ortho_edge(v[1],v[2],px,py)/area;
        float b=ortho_edge(v[2],v[0],px,py)/area;
        float c=ortho_edge(v[0],v[1],px,py)/area;
        if (a<0 || b<0 || c<0) continue; /* 标准 edge 权重：内部点均非负，与屏幕绕序无关 */
        float z=a*v[0].z+b*v[1].z+c*v[2].z;
        size_t index=(size_t)y*frame->width+x;
        if (frame->owner[index]!=0 && frame->depth[index]<=z) continue;
        frame->depth[index]=z;
        frame->owner[index]=id;
        frame->rgb[3*index]=color.r;
        frame->rgb[3*index+1]=color.g;
        frame->rgb[3*index+2]=color.b;
    }
}

static void draw_ortho_mesh(Frame *frame,const Mesh *mesh,const Rigid *rigid,Camera camera,Color color) {
    for (size_t i=0;i<mesh->count;i++) {
        Triangle world;
        for (int k=0;k<3;k++) world.v[k]=rigid ? rigid_apply(rigid,mesh->faces[i].v[k]) : mesh->faces[i].v[k];
        Vec normal=face_normal(world);
        if (dot(normal,camera.forward)>-1e-9f) continue; /* 正面法向与视线反向，点积为负 */
        Triangle view;
        for (int k=0;k<3;k++) view.v[k]=camera_space(camera,world.v[k]);
        Vec polygon[4];
        size_t count=clip_near(view,camera.near,polygon); /* 近裁 */
        if (count<3) continue;
        OVertex origin=ortho_project(frame,camera,polygon[0]);
        for (size_t j=1;j+1<count;j++) {
            OVertex tri[3]={origin,ortho_project(frame,camera,polygon[j]),ortho_project(frame,camera,polygon[j+1])};
            ortho_raster(frame,tri,color,1);
        }
    }
}

static void put(Frame *frame,int x,int y,Color color) {
    if (x<0 || y<0 || x>=frame->width || y>=frame->height) return;
    size_t i=((size_t)y*frame->width+x)*3;
    frame->rgb[i]=color.r; frame->rgb[i+1]=color.g; frame->rgb[i+2]=color.b;
}

static void draw_marker(Frame *frame,OVertex p,Color color) {
    int cx=(int)lroundf(p.x), cy=(int)lroundf(p.y);
    for (int d=-5;d<=5;d++) {
        put(frame,cx+d,cy,color);
        put(frame,cx,cy+d,color);
    }
}

static const Color BASE_TINT={240,166,102};
static const Color REVISED_TINT={102,196,206};
static const Color BASE_MARKER={255,226,160};
static const Color REVISED_MARKER={180,244,250};

static OVertex marker_position(const Compare *compare,int side,Vec local,Camera camera,const Frame *frame) {
    Vec world=side==0 ? local : rigid_apply(&compare->rigid,local);
    return ortho_project(frame,camera,camera_space(camera,world));
}

void compare_render_calib(const Compare *compare,Frame *base_frame,Frame *revised_frame) {
    Camera base_camera=compare_calib_camera(compare,0);
    Camera revised_camera=compare_calib_camera(compare,1);
    frame_clear(base_frame);
    frame_clear(revised_frame);
    draw_ortho_mesh(base_frame,&compare->base_mesh,NULL,base_camera,BASE_TINT);
    draw_ortho_mesh(revised_frame,&compare->revised_mesh,&compare->rigid,revised_camera,REVISED_TINT);
    for (size_t i=0;i<compare->pair_count;i++) {
        /* 只画已点过的半边；悬空的半个定位点不在另一取景里制造假标记 */
        if (compare->pairs[i].have_base)
            draw_marker(base_frame,marker_position(compare,0,compare->pairs[i].base,base_camera,base_frame),BASE_MARKER);
        if (compare->pairs[i].have_revised)
            draw_marker(revised_frame,marker_position(compare,1,compare->pairs[i].revised,revised_camera,revised_frame),REVISED_MARKER);
    }
}
