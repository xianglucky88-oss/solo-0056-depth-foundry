#include "foundry.h"
#include <math.h>

/* 逆深度空间里把检查线略微推向相机，避免与表面共面时的深度抖动。
   相对项随距离衰减，并由绝对项托底，量级远小于任意真实表面间的深度差。 */
#define LINE_BIAS_REL 1e-5f
#define LINE_BIAS_ABS 1e-6f

static float biased(float inv) {
    return inv + LINE_BIAS_ABS + LINE_BIAS_REL*fmaxf(inv,1e-3f);
}

static void draw_segment(Frame *frame,PixelVertex a,PixelVertex b,Color color) {
    float dx=b.x-a.x, dy=b.y-a.y;
    int steps=(int)ceilf(fmaxf(fabsf(dx),fabsf(dy)));
    if (steps<=0) {
        if (a.x<0 || a.y<0 || a.x>=frame->width || a.y>=frame->height) return;
        size_t i=(size_t)(int)a.y*frame->width+(int)a.x;
        if (biased(a.inv)>frame->depth[i]) {
            frame->rgb[3*i]=color.r; frame->rgb[3*i+1]=color.g; frame->rgb[3*i+2]=color.b;
        }
        return;
    }
    for (int s=0;s<=steps;s++) {
        float t=(float)s/steps;
        float x=a.x+dx*t, y=a.y+dy*t;
        if (x<0 || y<0 || x>=frame->width || y>=frame->height) continue;
        float inv=a.inv+(b.inv-a.inv)*t;
        size_t i=(size_t)(int)y*frame->width+(int)x;
        if (biased(inv)<=frame->depth[i]) continue;
        frame->rgb[3*i]=color.r;
        frame->rgb[3*i+1]=color.g;
        frame->rgb[3*i+2]=color.b;
    }
}

/* 视空间线段按近面裁剪，返回裁剪后的两个端点（输入为相机空间）。 */
static bool clip_segment(Vec a,Vec b,float near,PixelVertex *out_a,PixelVertex *out_b,
                         const Frame *frame,Camera camera) {
    bool a_in=a.z>=near, b_in=b.z>=near;
    if (!a_in && !b_in) return false;
    if (a_in != b_in) {
        float t=(near-a.z)/(b.z-a.z);
        Vec p=add(a,scale(subtract(b,a),t));
        p.z=near;
        if (a_in) { *out_a=project(frame,camera,a); *out_b=project(frame,camera,p); }
        else      { *out_a=project(frame,camera,p); *out_b=project(frame,camera,b); }
    } else {
        *out_a=project(frame,camera,a);
        *out_b=project(frame,camera,b);
    }
    return true;
}

void render_edges(Frame *frame,const Object *object,Mesh *mesh,float crease_degrees,Camera camera) {
    mesh_ensure_edges(mesh);
    if (!mesh->edges.built) return;
    for (size_t f=0;f<mesh->count;f++) {
        Triangle world=object_face(object,mesh->faces[f]);
        Vec normal=face_normal(world);
        if (dot(normal,subtract(camera.eye,world.v[0]))<=0) continue;  /* 背面不画，只检查眼前表面 */
        Vec view[3];
        for (int k=0;k<3;k++) view[k]=camera_space(camera,world.v[k]);
        for (int k=0;k<3;k++) {
            uint32_t ia=mesh->index[3*f+k], ib=mesh->index[3*f+(k+1)%3];
            const EdgeInfo *info;
            if (ia==UINT32_MAX || ib==UINT32_MAX) {
                /* 无来源索引的合成网格：用确定的合成键查询。 */
                info=edge_lookup(&mesh->edges,synthetic_key(f,k),synthetic_key(f,(k+1)%3));
            } else {
                info=edge_lookup(&mesh->edges,ia,ib);
            }
            if (!info) continue;
            EdgeClass class_id=edge_classify(info,crease_degrees);
            if (class_id==EDGE_SMOOTH) continue;  /* 共面内部对角线不点亮 */
            PixelVertex pa,pb;
            if (!clip_segment(view[k],view[(k+1)%3],camera.near,&pa,&pb,frame,camera)) continue;
            draw_segment(frame,pa,pb,edge_color(class_id));
        }
    }
}
