#include "foundry.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define DEGREES_TO_RADIANS 0.01745329251994329577f
#define RECOVERY_LIMIT_DEGREES 90.0f
#define RECOVERY_MIN_SPAN_DEGREES 1.0f
#define RECOVERY_STEP_DEGREES 0.5f
#define RAY_SLACK 1e-3f
#define BISECTION_STEPS 32

typedef struct { Triangle tri; Vec normal; Vec low, high; } WorldFace;

static bool face_degenerate(Triangle face) {
    Vec e1=subtract(face.v[1],face.v[0]);
    Vec e2=subtract(face.v[2],face.v[0]);
    float l1=dot(e1,e1), l2=dot(e2,e2);
    float area=dot(cross(e1,e2),cross(e1,e2));
    return !(l1>0 && l2>0) || area<=1e-12f*l1*l2;
}

bool object_inspect_face(const Object *object,const char *group,size_t *face) {
    if (!group || strncmp(group,"inspect_",8)!=0) return false;
    size_t match=0, count=0;
    for (size_t i=0;i<object->mesh.count;i++) {
        const char *name=object->mesh.groups[i];
        if (!name || strcmp(name,group)!=0) continue;
        match=i;
        count++;
    }
    if (count!=1 || face_degenerate(object->mesh.faces[match])) return false;
    if (face) *face=match;
    return true;
}

void checkpoint_clear(Checkpoint *checkpoint) {
    *checkpoint=(Checkpoint){0};
}

static Vec point_from_bary(Triangle face,const float bary[3]) {
    return add(add(scale(face.v[0],bary[0]),scale(face.v[1],bary[1])),scale(face.v[2],bary[2]));
}

static bool barycentric(Triangle face,Vec point,float bary[3]) {
    Vec e1=subtract(face.v[1],face.v[0]);
    Vec e2=subtract(face.v[2],face.v[0]);
    Vec rel=subtract(point,face.v[0]);
    float d00=dot(e1,e1), d01=dot(e1,e2), d11=dot(e2,e2);
    float d20=dot(rel,e1), d21=dot(rel,e2);
    float den=d00*d11-d01*d01;
    if (!(fabsf(den)>1e-20f)) return false;
    float v=(d11*d20-d01*d21)/den;
    float w=(d00*d21-d01*d20)/den;
    bary[0]=1-v-w;
    bary[1]=v;
    bary[2]=w;
    return true;
}

static bool ray_triangle(Vec origin,Vec direction,Triangle face,float *distance) {
    Vec e1=subtract(face.v[1],face.v[0]);
    Vec e2=subtract(face.v[2],face.v[0]);
    Vec p=cross(direction,e2);
    float det=dot(e1,p);
    if (fabsf(det)<1e-12f) return false;
    float inv=1/det;
    Vec tv=subtract(origin,face.v[0]);
    float u=dot(tv,p)*inv;
    if (u<0 || u>1) return false;
    Vec q=cross(tv,e1);
    float v=dot(direction,q)*inv;
    if (v<0 || u+v>1) return false;
    float t=dot(e2,q)*inv;
    if (!(t>0)) return false;
    *distance=t;
    return true;
}

static bool segment_hits_box(Vec origin,Vec direction,const WorldFace *face) {
    float low=0, high=1;
    for (int axis=0;axis<3;axis++) {
        float start=axis==0?origin.x:axis==1?origin.y:origin.z;
        float delta=axis==0?direction.x:axis==1?direction.y:direction.z;
        float box_low=axis==0?face->low.x:axis==1?face->low.y:face->low.z;
        float box_high=axis==0?face->high.x:axis==1?face->high.y:face->high.z;
        if (fabsf(delta)<1e-12f) {
            if (start<box_low || start>box_high) return false;
            continue;
        }
        float t1=(box_low-start)/delta, t2=(box_high-start)/delta;
        if (t1>t2) { float swap=t1; t1=t2; t2=swap; }
        if (t1>low) low=t1;
        if (t2<high) high=t2;
        if (low>high) return false;
    }
    return true;
}

static WorldFace *world_faces(const Scene *scene,size_t *count) {
    size_t total=0;
    for (size_t i=0;i<scene->count;i++) total+=scene->objects[i].mesh.count;
    *count=total;
    if (!total) return NULL;
    WorldFace *faces=malloc(total*sizeof(*faces));
    if (!faces) return NULL;
    size_t next=0;
    for (size_t i=0;i<scene->count;i++) {
        const Object *object=&scene->objects[i];
        for (size_t j=0;j<object->mesh.count;j++) {
            Triangle world=object_face(object,object->mesh.faces[j]);
            Vec low=world.v[0], high=world.v[0];
            for (int k=1;k<3;k++) {
                low=(Vec){fminf(low.x,world.v[k].x),fminf(low.y,world.v[k].y),fminf(low.z,world.v[k].z)};
                high=(Vec){fmaxf(high.x,world.v[k].x),fmaxf(high.y,world.v[k].y),fmaxf(high.z,world.v[k].z)};
            }
            faces[next++]=(WorldFace){world,face_normal(world),low,high};
        }
    }
    return faces;
}

static bool occluded(const WorldFace *faces,size_t count,Camera camera,Vec point) {
    Vec direction=subtract(point,camera.eye);
    for (size_t i=0;i<count;i++) {
        const WorldFace *face=&faces[i];
        if (!segment_hits_box(camera.eye,direction,face)) continue;
        if (dot(face->normal,subtract(camera.eye,face->tri.v[0]))<=0) continue;
        float t;
        if (!ray_triangle(camera.eye,direction,face->tri,&t)) continue;
        if (t<=RAY_SLACK || t>=1-RAY_SLACK) continue;
        Vec hit=add(camera.eye,scale(direction,t));
        if (camera_space(camera,hit).z<camera.near) continue;
        return true;
    }
    return false;
}

static Camera aim_camera(Vec eye,Vec point,float near,float zoom,Vec previous_right) {
    Vec forward=unit(subtract(point,eye));
    Vec right=cross(forward,(Vec){0,1,0});
    if (dot(right,right)<1e-12f) {
        right=(Vec){previous_right.x,0,previous_right.z};
        if (dot(right,right)<1e-12f) right=(Vec){1,0,0};
    }
    right=unit(right);
    Vec up=cross(right,forward);
    if (dot(up,up)<1e-12f) up=(Vec){0,0,-1};
    return (Camera){eye,right,up,forward,near,zoom};
}

static bool visible_with(const WorldFace *faces,size_t count,Camera camera,Vec point,Vec normal) {
    Vec view=camera_space(camera,point);
    if (!(view.z>=camera.near)) return false;
    Vec to_eye=subtract(camera.eye,point);
    /* Require a clear front-facing view; an exactly edge-on ray is not
       "seen from the front" and makes the facing test float-fragile. */
    if (dot(normal,to_eye)<=1e-6f*(1+sqrtf(dot(to_eye,to_eye)))) return false;
    return !occluded(faces,count,camera,point);
}

/* A candidate camera that keeps the eye's height and its distance to the
   checkpoint point, rotating the eye about the vertical axis through it. */
static Camera rotated_camera(Vec point,Vec relative,float signed_degrees,Camera source) {
    Vec offset=rotate_y(relative,signed_degrees*DEGREES_TO_RADIANS);
    return aim_camera(add(point,offset),point,source.near,source.zoom,source.right);
}

bool checkpoint_update(Checkpoint *checkpoint,const Scene *scene) {
    if (!checkpoint->active || checkpoint->object>=scene->count) return false;
    const Object *object=&scene->objects[checkpoint->object];
    size_t face;
    if (!object_inspect_face(object,checkpoint->group,&face)) return false;
    checkpoint->point=point_from_bary(object_face(object,object->mesh.faces[face]),checkpoint->bary);
    return true;
}

bool checkpoint_record(Checkpoint *checkpoint,const Scene *scene,Camera camera,const Frame *frame,int pixel_x,int pixel_y) {
    if (pixel_x<0 || pixel_y<0 || pixel_x>=frame->width || pixel_y>=frame->height) return false;
    float factor=frame->height*.5f*camera.zoom;
    if (!(factor>0)) return false;
    float screen_x=pixel_x+.5f, screen_y=pixel_y+.5f;
    float ndc_x=(screen_x-frame->width*.5f)/factor;
    float ndc_y=(frame->height*.5f-screen_y)/factor;
    Vec direction=add(camera.forward,add(scale(camera.right,ndc_x),scale(camera.up,ndc_y)));

    float nearest=0;
    size_t hit_object=0, hit_face=0;
    bool found=false;
    for (size_t i=0;i<scene->count;i++) {
        const Object *object=&scene->objects[i];
        for (size_t j=0;j<object->mesh.count;j++) {
            Triangle world=object_face(object,object->mesh.faces[j]);
            Vec normal=face_normal(world);
            if (dot(normal,subtract(camera.eye,world.v[0]))<=0) continue;
            float distance;
            if (!ray_triangle(camera.eye,direction,world,&distance)) continue;
            Vec hit_point=add(camera.eye,scale(direction,distance));
            if (camera_space(camera,hit_point).z<camera.near) continue;
            if (found && distance>=nearest) continue;
            nearest=distance;
            hit_object=i;
            hit_face=j;
            found=true;
        }
    }
    if (!found) return false;

    const Object *object=&scene->objects[hit_object];
    const char *group=object->mesh.groups[hit_face];
    size_t valid_face;
    if (!object_inspect_face(object,group,&valid_face)) return false;

    Triangle world=object_face(object,object->mesh.faces[hit_face]);
    Vec hit=add(camera.eye,scale(direction,nearest));
    float bary[3];
    if (!barycentric(world,hit,bary)) return false;
    for (int i=0;i<3;i++) if (!isfinite(bary[i]) || bary[i]<-1e-4f || bary[i]>1+1e-4f) return false;

    checkpoint->active=true;
    checkpoint->object=hit_object;
    size_t length=strlen(group);
    if (length>=CHECKPOINT_GROUP_MAX) length=CHECKPOINT_GROUP_MAX-1;
    memcpy(checkpoint->group,group,length);
    checkpoint->group[length]='\0';
    checkpoint->bary[0]=bary[0];
    checkpoint->bary[1]=bary[1];
    checkpoint->bary[2]=bary[2];
    checkpoint->point=hit;
    return true;
}

bool checkpoint_visible(const Scene *scene,const Checkpoint *checkpoint,Camera camera) {
    if (!checkpoint->active || checkpoint->object>=scene->count) return false;
    const Object *object=&scene->objects[checkpoint->object];
    size_t face;
    if (!object_inspect_face(object,checkpoint->group,&face)) return false;
    Triangle world=object_face(object,object->mesh.faces[face]);
    Vec point=point_from_bary(world,checkpoint->bary);
    Vec relative=subtract(camera.eye,point);
    if (dot(relative,relative)<1e-12f) return false;
    Camera aimed=aim_camera(camera.eye,point,camera.near,camera.zoom,camera.right);
    size_t count=0;
    WorldFace *faces=world_faces(scene,&count);
    bool okay=visible_with(faces,count,aimed,point,face_normal(world));
    free(faces);
    return okay;
}

static bool visible_at(const WorldFace *faces,size_t count,Vec point,Vec normal,Camera source,Vec relative,float angle) {
    Camera candidate=rotated_camera(point,relative,angle,source);
    return visible_with(faces,count,candidate,point,normal);
}

/* Locate the exact boundary of a visible run. `inside` is visible, `outside`
   is not; returns the angle on the visible side. */
static float refine_boundary(const WorldFace *faces,size_t count,Vec point,Vec normal,Camera source,Vec relative,float inside,float outside) {
    for (int step=0;step<BISECTION_STEPS;step++) {
        float mid=(inside+outside)*.5f;
        if (visible_at(faces,count,point,normal,source,relative,mid)) inside=mid; else outside=mid;
    }
    return inside;
}

/* Nearest rotation within the allowed range at which the checkpoint satisfies
   every visibility condition. A usable position must lie inside a continuous
   visible span of at least one degree. Returns the signed near-edge angle of
   the nearest such span, which is itself visible. */
static bool find_visible_angle(const WorldFace *faces,size_t count,Vec point,Vec normal,Camera source,float *out_angle) {
    const int steps=(int)(RECOVERY_LIMIT_DEGREES/RECOVERY_STEP_DEGREES);
    const int samples=steps*2+1;
    bool visible[721];
    if (samples>721) return false;
    Vec relative=subtract(source.eye,point);
    for (int k=0;k<samples;k++) {
        float angle=((float)k-steps)*RECOVERY_STEP_DEGREES;
        visible[k]=visible_at(faces,count,point,normal,source,relative,angle);
    }
    float best_magnitude=0;
    float best_angle=0;
    bool found=false;
    int k=0;
    while (k<samples) {
        if (!visible[k]) { k++; continue; }
        int start=k;
        while (k+1<samples && visible[k+1]) k++;
        int stop=k;
        float start_angle=((float)start-steps)*RECOVERY_STEP_DEGREES;
        float stop_angle=((float)stop-steps)*RECOVERY_STEP_DEGREES;
        if (start>0) start_angle=refine_boundary(faces,count,point,normal,source,relative,start_angle,((float)(start-1)-steps)*RECOVERY_STEP_DEGREES);
        else start_angle=-RECOVERY_LIMIT_DEGREES;
        if (stop<samples-1) stop_angle=refine_boundary(faces,count,point,normal,source,relative,stop_angle,((float)(stop+1)-steps)*RECOVERY_STEP_DEGREES);
        else stop_angle=RECOVERY_LIMIT_DEGREES;
        float span=fabsf(stop_angle-start_angle);
        if (span>=RECOVERY_MIN_SPAN_DEGREES) {
            float near_angle=fabsf(start_angle)<=fabsf(stop_angle) ? start_angle : stop_angle;
            float magnitude=fabsf(near_angle);
            if (!found || magnitude<best_magnitude) {
                best_magnitude=magnitude;
                best_angle=near_angle;
                found=true;
            }
        }
        k++;
    }
    if (!found) return false;
    /* Step just inside the interval so the result stays robust against
       floating-point noise while keeping the extra turn far below one degree. */
    if (visible_at(faces,count,point,normal,source,relative,best_angle)) { *out_angle=best_angle; return true; }
    static const float nudges[]={0.05f,0.1f,0.25f,0.5f};
    for (size_t i=0;i<sizeof(nudges)/sizeof(*nudges);i++) {
        float candidate=best_angle+(best_angle<0?-1.0f:1.0f)*nudges[i];
        if (visible_at(faces,count,point,normal,source,relative,candidate)) { *out_angle=candidate; return true; }
        candidate=best_angle-(best_angle<0?-1.0f:1.0f)*nudges[i];
        if (visible_at(faces,count,point,normal,source,relative,candidate)) { *out_angle=candidate; return true; }
    }
    return false;
}

bool checkpoint_recover(const Scene *scene,const Checkpoint *checkpoint,Camera *camera) {
    if (!checkpoint->active || checkpoint->object>=scene->count) return false;
    const Object *object=&scene->objects[checkpoint->object];
    size_t face;
    if (!object_inspect_face(object,checkpoint->group,&face)) return false;
    Triangle world=object_face(object,object->mesh.faces[face]);
    Vec point=point_from_bary(world,checkpoint->bary);
    Vec normal=face_normal(world);
    Vec relative=subtract(camera->eye,point);
    if (dot(relative,relative)<1e-12f) return false;

    size_t count=0;
    WorldFace *faces=world_faces(scene,&count);
    float horizontal=sqrtf(relative.x*relative.x+relative.z*relative.z);
    /* A camera nearly over the point has no meaningful yaw, so only the
       current position is considered. */
    bool spear=horizontal<=1e-4f*(1+fabsf(relative.y));

    bool solved=false;
    Camera aimed=aim_camera(camera->eye,point,camera->near,camera->zoom,camera->right);
    if (spear) {
        /* Straight above or below the point: only the current position is
           considered, and the horizontal screen sense is preserved. */
        if (visible_with(faces,count,aimed,point,normal)) {
            *camera=aimed;
            solved=true;
        }
    } else if (visible_with(faces,count,aimed,point,normal)) {
        /* The eye already works; just re-centre the view on the point. */
        *camera=aimed;
        solved=true;
    } else {
        float angle;
        if (find_visible_angle(faces,count,point,normal,*camera,&angle)) {
            *camera=rotated_camera(point,relative,angle,*camera);
            solved=true;
        }
    }
    free(faces);
    return solved;
}
