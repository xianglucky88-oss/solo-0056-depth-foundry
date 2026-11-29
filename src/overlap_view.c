#include "overlap_view.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define MARK_FILL 1u
#define MARK_EDGE 2u

static float vec_at(Vec v,int axis) {
    return axis==0 ? v.x : axis==1 ? v.y : v.z;
}

static Vec vec_set(int c0,int c1,int axis,const Vec *normal,float plane_d,float u,float v) {
    float values[3];
    values[c0]=u; values[c1]=v;
    values[axis]=(plane_d-vec_at(*normal,c0)*u-vec_at(*normal,c1)*v)/vec_at(*normal,axis);
    return (Vec){values[0],values[1],values[2]};
}

static Vec local_to_world(const Object *object,Vec local) {
    return add(rotate_y(scale(local,object->scale),object->angle),object->position);
}

static Vec world_to_local(const Object *object,Vec world) {
    Vec centered=subtract(world,object->position);
    float c=cosf(object->angle), s=sinf(object->angle);
    Vec rotated={c*centered.x-s*centered.z,centered.y,s*centered.x+c*centered.z};
    return scale(rotated,1/object->scale);
}

/* Recover the surface point at a pixel center using the frame's inverse depth. */
static Vec pixel_local(const Frame *frame,const Object *object,Camera camera,int x,int y) {
    float inv=frame->depth[(size_t)y*frame->width+x];
    float view_z=1/inv;
    float denom=frame->height*.5f*camera.zoom;
    float view_x=((float)x+.5f-frame->width*.5f)*view_z/denom;
    float view_y=(frame->height*.5f-((float)y+.5f))*view_z/denom;
    Vec world=add(camera.eye,add(add(scale(camera.right,view_x),scale(camera.up,view_y)),
                                 scale(camera.forward,view_z)));
    return world_to_local(object,world);
}

/* Rasterize the selected object exactly like the normal pipeline, recording the
   original mesh face that wins each owned pixel. */
static int *resolve_visible_faces(const Frame *frame,const Object *object,uint16_t object_id,Camera camera) {
    size_t pixels=(size_t)frame->width*frame->height;
    int *visible=malloc(pixels*sizeof(*visible));
    if (!visible) return NULL;
    for (size_t i=0;i<pixels;i++) visible[i]=-1;
    for (size_t face=0;face<object->mesh.count;face++) {
        Triangle world=object_face(object,object->mesh.faces[face]);
        Vec normal=face_normal(world);
        if (dot(normal,subtract(camera.eye,world.v[0]))<=0) continue;
        Triangle view;
        for (int j=0;j<3;j++) view.v[j]=camera_space(camera,world.v[j]);
        Vec polygon[4];
        size_t count=clip_near(view,camera.near,polygon);
        if (count<3) continue;
        PixelVertex origin=project(frame,camera,polygon[0]);
        for (size_t j=1;j+1<count;j++) {
            PixelVertex tri[3]={origin,project(frame,camera,polygon[j]),project(frame,camera,polygon[j+1])};
            float area=edge(tri[0],tri[1],tri[2].x,tri[2].y);
            if (fabsf(area)<1e-7f) continue;
            int min_x=(int)fmaxf(0,floorf(fminf(tri[0].x,fminf(tri[1].x,tri[2].x))));
            int max_x=(int)fminf(frame->width-1,ceilf(fmaxf(tri[0].x,fmaxf(tri[1].x,tri[2].x))));
            int min_y=(int)fmaxf(0,floorf(fminf(tri[0].y,fminf(tri[1].y,tri[2].y))));
            int max_y=(int)fminf(frame->height-1,ceilf(fmaxf(tri[0].y,fmaxf(tri[1].y,tri[2].y))));
            for (int y=min_y;y<=max_y;y++) for (int x=min_x;x<=max_x;x++) {
                float a=edge(tri[1],tri[2],x+.5f,y+.5f)/area;
                float b=edge(tri[2],tri[0],x+.5f,y+.5f)/area;
                float cc=edge(tri[0],tri[1],x+.5f,y+.5f)/area;
                if (a<0 || b<0 || cc<0) continue;
                size_t index=(size_t)y*frame->width+x;
                float inv=a*tri[0].inv+b*tri[1].inv+cc*tri[2].inv;
                if (frame->owner[index]!=object_id || inv<frame->depth[index]-1e-9f) continue;
                visible[index]=(int)face;
            }
        }
    }
    return visible;
}

static void mark_pixel(Frame *frame,const int *visible,uint8_t *marks,int x,int y,
                       const Object *object,uint16_t object_id,
                       const OverlapReport *report,Camera camera,uint8_t kind,
                       size_t *scratch,size_t scratch_cap) {
    if (x<0 || y<0 || x>=frame->width || y>=frame->height) return;
    size_t index=(size_t)y*frame->width+x;
    if (frame->owner[index]!=object_id) return;
    int face=visible[index];
    if (face<0) return;
    Vec local=pixel_local(frame,object,camera,x,y);
    if (overlap_query(report,&object->mesh,(size_t)face,local,scratch,scratch_cap)==0) return;
    marks[index]|=kind;
}

static void raster_segment(Frame *frame,PixelVertex a,PixelVertex b,const int *visible,
                           uint8_t *marks,const Object *object,uint16_t object_id,
                           const OverlapReport *report,Camera camera,
                           size_t *scratch,size_t scratch_cap) {
    int x0=(int)floorf(a.x), y0=(int)floorf(a.y);
    int x1=(int)floorf(b.x), y1=(int)floorf(b.y);
    int dx=abs(x1-x0), dy=abs(y1-y0);
    int sx=x0<x1?1:-1, sy=y0<y1?1:-1;
    int error=dx-dy, x=x0, y=y0;
    for (;;) {
        mark_pixel(frame,visible,marks,x,y,object,object_id,report,camera,MARK_EDGE,
                   scratch,scratch_cap);
        if (x==x1 && y==y1) break;
        int two=2*error;
        if (two>-dy) { error-=dy; x+=sx; }
        if (two<dx) { error+=dx; y+=sy; }
    }
}

static void draw_region(Frame *frame,const OverlapPlane *group,const OverlapRegion *region,
                        const int *visible,uint8_t *marks,const Object *object,
                        uint16_t object_id,const OverlapReport *report,Camera camera,
                        size_t *scratch,size_t scratch_cap) {
    int c0=group->comps[0], c1=group->comps[1], axis=group->axis;
    PixelVertex verts[6];
    int count=0;
    for (int i=0;i<region->count;i++) {
        Vec local=vec_set(c0,c1,axis,&group->normal,group->plane_d,region->point[i][0],region->point[i][1]);
        Vec view=camera_space(camera,local_to_world(object,local));
        if (view.z<camera.near) continue;
        verts[count++]=project(frame,camera,view);
    }
    if (count<3) return;
    for (int i=1;i+1<count;i++) {
        PixelVertex tri[3]={verts[0],verts[i],verts[i+1]};
        float area=edge(tri[0],tri[1],tri[2].x,tri[2].y);
        if (fabsf(area)<1e-7f) continue;
        int min_x=(int)fmaxf(0,floorf(fminf(tri[0].x,fminf(tri[1].x,tri[2].x))));
        int max_x=(int)fminf(frame->width-1,ceilf(fmaxf(tri[0].x,fmaxf(tri[1].x,tri[2].x))));
        int min_y=(int)fmaxf(0,floorf(fminf(tri[0].y,fminf(tri[1].y,tri[2].y))));
        int max_y=(int)fminf(frame->height-1,ceilf(fmaxf(tri[0].y,fmaxf(tri[1].y,tri[2].y))));
        for (int y=min_y;y<=max_y;y++) for (int x=min_x;x<=max_x;x++) {
            float aa=edge(tri[1],tri[2],x+.5f,y+.5f)/area;
            float bb=edge(tri[2],tri[0],x+.5f,y+.5f)/area;
            float cc=edge(tri[0],tri[1],x+.5f,y+.5f)/area;
            if (aa<0 || bb<0 || cc<0) continue;
            mark_pixel(frame,visible,marks,x,y,object,object_id,report,camera,MARK_FILL,
                       scratch,scratch_cap);
        }
    }
    /* Boundary edges, clipped to the near plane like the ordinary pipeline. */
    for (int i=0;i<region->count;i++) {
        Vec l0=vec_set(c0,c1,axis,&group->normal,group->plane_d,region->point[i][0],region->point[i][1]);
        const float *next=region->point[(i+1)%region->count];
        Vec l1=vec_set(c0,c1,axis,&group->normal,group->plane_d,next[0],next[1]);
        Vec w0=camera_space(camera,local_to_world(object,l0));
        Vec w1=camera_space(camera,local_to_world(object,l1));
        bool in0=w0.z>=camera.near, in1=w1.z>=camera.near;
        if (!in0 && !in1) continue;
        if (in0 && in1) {
            raster_segment(frame,project(frame,camera,w0),project(frame,camera,w1),
                           visible,marks,object,object_id,report,camera,scratch,scratch_cap);
        } else {
            float t=(camera.near-w0.z)/(w1.z-w0.z);
            Vec clipped=add(w0,scale(subtract(w1,w0),t));
            clipped.z=camera.near;
            if (in0) raster_segment(frame,project(frame,camera,w0),project(frame,camera,clipped),
                                    visible,marks,object,object_id,report,camera,scratch,scratch_cap);
            else raster_segment(frame,project(frame,camera,clipped),project(frame,camera,w1),
                                visible,marks,object,object_id,report,camera,scratch,scratch_cap);
        }
    }
}

void overlap_overlay(Frame *frame,const Object *object,uint16_t object_id,
                     const OverlapReport *report,Camera camera) {
    int *visible=resolve_visible_faces(frame,object,object_id,camera);
    if (!visible) return;
    size_t pixels=(size_t)frame->width*frame->height;
    uint8_t *marks=calloc(pixels,sizeof(*marks));
    size_t scratch_cap=object->mesh.count+1;
    size_t *scratch=malloc(scratch_cap*sizeof(*scratch));
    if (!marks || !scratch) { free(visible); free(marks); free(scratch); return; }
    for (size_t g=0;g<report->plane_count;g++) {
        const OverlapPlane *group=&report->planes[g];
        for (size_t r=0;r<group->region_count;r++)
            draw_region(frame,group,&group->regions[r],visible,marks,object,object_id,
                        report,camera,scratch,scratch_cap);
    }
    for (size_t i=0;i<pixels;i++) {
        if (!marks[i]) continue;
        size_t p=3*i;
        if (marks[i]&MARK_EDGE) { frame->rgb[p]=255; frame->rgb[p+1]=255; frame->rgb[p+2]=255; }
        else { frame->rgb[p]=255; frame->rgb[p+1]=46; frame->rgb[p+2]=148; }
    }
    free(visible); free(marks); free(scratch);
}

size_t overlap_pick(const Frame *frame,const Object *object,uint16_t object_id,
                    const OverlapReport *report,Camera camera,int x,int y,
                    size_t *out_faces,size_t capacity) {
    if (x<0 || y<0 || x>=frame->width || y>=frame->height) return 0;
    size_t index=(size_t)y*frame->width+x;
    if (frame->owner[index]!=object_id) return 0;
    int *visible=resolve_visible_faces(frame,object,object_id,camera);
    if (!visible) return 0;
    int face=visible[index];
    free(visible);
    if (face<0) return 0;
    Vec local=pixel_local(frame,object,camera,x,y);
    return overlap_query(report,&object->mesh,(size_t)face,local,out_faces,capacity);
}
