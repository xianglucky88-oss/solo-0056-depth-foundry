#include "foundry.h"
#include <float.h>
#include <math.h>
#include <stdlib.h>

#define HIT_EPS 1e-5f
#define LEAF_SIZE 4
#define STACK_CAPACITY 64
_Static_assert(STACK_CAPACITY>=18,"shadow BVH traversal stack must fit the 50k-face depth bound");

typedef struct {
    Triangle face;
    bool open;
    uint16_t owner;
    int32_t face_index;
    Vec center;
} Prim;

typedef struct {
    Prim *items;
    ShadowNode *nodes;
    uint32_t *order;
    uint32_t node_count;
    uint32_t depth;
} Builder;

static float vec_axis(Vec v,int axis) {
    return axis==0 ? v.x : (axis==1 ? v.y : v.z);
}

static void box_include(Vec *low,Vec *high,Vec point) {
    low->x=fminf(low->x,point.x); low->y=fminf(low->y,point.y); low->z=fminf(low->z,point.z);
    high->x=fmaxf(high->x,point.x); high->y=fmaxf(high->y,point.y); high->z=fmaxf(high->z,point.z);
}

static void node_bounds(const ShadowNode *node,const Prim *items,const uint32_t *order,Vec *low,Vec *high) {
    *low=(Vec){FLT_MAX,FLT_MAX,FLT_MAX};
    *high=(Vec){-FLT_MAX,-FLT_MAX,-FLT_MAX};
    for (uint32_t i=0;i<node->count;i++)
        for (int j=0;j<3;j++) box_include(low,high,items[order[node->first+i]].face.v[j]);
}

static void swap_order(uint32_t *order,uint32_t a,uint32_t b) {
    uint32_t swap=order[a];
    order[a]=order[b];
    order[b]=swap;
}

static uint32_t partition(Builder *builder,uint32_t lo,uint32_t hi,int axis,uint32_t pivot) {
    float value=vec_axis(builder->items[builder->order[pivot]].center,axis);
    swap_order(builder->order,pivot,hi-1);
    uint32_t store=lo;
    for (uint32_t i=lo;i<hi-1;i++) {
        if (vec_axis(builder->items[builder->order[i]].center,axis)<value) {
            swap_order(builder->order,i,store);
            store++;
        }
    }
    swap_order(builder->order,store,hi-1);
    return store;
}

static void nth_partition(Builder *builder,uint32_t lo,uint32_t hi,uint32_t target,int axis) {
    while (hi-lo>1) {
        uint32_t mid=lo+(hi-lo)/2;
        uint32_t pivot=mid;
        float a=vec_axis(builder->items[builder->order[lo]].center,axis);
        float b=vec_axis(builder->items[builder->order[mid]].center,axis);
        float c=vec_axis(builder->items[builder->order[hi-1]].center,axis);
        if ((a<=b && b<=c) || (c<=b && b<=a)) pivot=mid;
        else if ((b<=a && a<=c) || (c<=a && a<=b)) pivot=lo;
        else pivot=hi-1;
        uint32_t split=partition(builder,lo,hi,axis,pivot);
        if (split==target) return;
        if (target<split) hi=split;
        else lo=split+1;
    }
}

static uint32_t build_node(Builder *builder,uint32_t first,uint32_t count,uint32_t level) {
    if (level>builder->depth) builder->depth=level;
    uint32_t index=builder->node_count++;
    ShadowNode *node=&builder->nodes[index];
    node->first=first;
    node->count=count;
    node->left=node->right=UINT32_MAX;
    node_bounds(node,builder->items,builder->order,&node->low,&node->high);
    if (count<=LEAF_SIZE) return index;
    Vec size=subtract(node->high,node->low);
    int axis=size.x>=size.y && size.x>=size.z ? 0 : (size.y>=size.z ? 1 : 2);
    uint32_t middle=first+count/2;
    nth_partition(builder,first,first+count,middle,axis);
    node->left=build_node(builder,first,middle-first,level+1);
    node->right=build_node(builder,middle,count-(middle-first),level+1);
    node->count=0; /* 内部节点：遍历以 count==0 分支下降 */
    return index;
}

bool shadow_accel_build(ShadowAccel *accel,const Scene *scene) {
    *accel=(ShadowAccel){0};
    size_t total=0;
    for (size_t i=0;i<scene->count;i++) total+=scene->objects[i].mesh.count;
    if (total==0) return true;
    Prim *items=malloc(total*sizeof(*items));
    ShadowNode *nodes=malloc((total*2+1)*sizeof(*nodes));
    uint32_t *order=malloc(total*sizeof(*order));
    ShadowPrimitive *primitives=malloc(total*sizeof(*primitives));
    if (!items || !nodes || !order || !primitives) {
        free(items); free(nodes); free(order); free(primitives);
        return false;
    }
    size_t written=0;
    for (size_t o=0;o<scene->count;o++) {
        const Object *object=&scene->objects[o];
        for (size_t f=0;f<object->mesh.count;f++) {
            Triangle world=object_face(object,object->mesh.faces[f]);
            Prim *prim=&items[written];
            prim->face=world;
            prim->open=object->mesh.open[f];
            prim->owner=(uint16_t)(o+1);
            prim->face_index=(int32_t)f;
            prim->center=scale(add(world.v[0],add(world.v[1],world.v[2])),1.f/3.f);
            order[written]=(uint32_t)written;
            written++;
        }
    }
    Builder builder={.items=items,.nodes=nodes,.order=order,.node_count=0,.depth=0};
    build_node(&builder,0,(uint32_t)total,0);
    for (size_t i=0;i<total;i++) {
        const Prim *prim=&items[order[i]];
        primitives[i]=(ShadowPrimitive){.face=prim->face,.open=prim->open,.owner=prim->owner,.face_index=prim->face_index};
    }
    accel->primitives=primitives;
    accel->primitive_count=total;
    accel->nodes=nodes;
    accel->node_count=builder.node_count;
    accel->depth=builder.depth;
    if (builder.depth+2>STACK_CAPACITY) {
        shadow_accel_destroy(accel);
        free(items);
        free(order);
        return false;
    }
    free(items);
    free(order);
    return true;
}

void shadow_accel_destroy(ShadowAccel *accel) {
    free(accel->primitives);
    free(accel->nodes);
    *accel=(ShadowAccel){0};
}

static bool ray_triangle(Triangle face,Vec origin,Vec direction,float *distance) {
    Vec edge1=subtract(face.v[1],face.v[0]);
    Vec edge2=subtract(face.v[2],face.v[0]);
    Vec pvec=cross(direction,edge2);
    float det=dot(edge1,pvec);
    if (fabsf(det)<1e-12f) return false; /* 沿面擦过不算 */
    float inverse=1/det;
    Vec tvec=subtract(origin,face.v[0]);
    float u=dot(tvec,pvec)*inverse;
    if (u<0 || u>1) return false;
    Vec qvec=cross(tvec,edge1);
    float v=dot(direction,qvec)*inverse;
    if (v<0 || u+v>1) return false;
    float t=dot(edge2,qvec)*inverse;
    if (t<=HIT_EPS) return false; /* 只接受正距离处的相交，穿过边缘也算 */
    *distance=t;
    return true;
}

static bool node_hit(Vec low,Vec high,Vec origin,Vec direction) {
    float tmin=0, tmax=FLT_MAX;
    for (int axis=0;axis<3;axis++) {
        float origin_value=vec_axis(origin,axis);
        float direction_value=vec_axis(direction,axis);
        float low_value=vec_axis(low,axis);
        float high_value=vec_axis(high,axis);
        if (fabsf(direction_value)<1e-12f) {
            if (origin_value<low_value || origin_value>high_value) return false;
            continue;
        }
        float inverse=1/direction_value;
        float near=(low_value-origin_value)*inverse;
        float far=(high_value-origin_value)*inverse;
        if (near>far) { float swap=near; near=far; far=swap; }
        tmin=fmaxf(tmin,near);
        tmax=fminf(tmax,far);
        if (tmin>tmax) return false;
    }
    return tmax>HIT_EPS;
}

bool shadow_blocked(const ShadowAccel *accel,Vec point,Vec light,uint16_t owner,int32_t face) {
    if (accel->node_count==0) return false;
    uint32_t stack[STACK_CAPACITY];
    int top=0;
    stack[top++]=0;
    while (top>0) {
        const ShadowNode *node=&accel->nodes[stack[--top]];
        if (!node_hit(node->low,node->high,point,light)) continue;
        if (node->count) {
            for (uint32_t i=node->first;i<node->first+node->count;i++) {
                const ShadowPrimitive *primitive=&accel->primitives[i];
                if (primitive->open) continue;
                if (owner && primitive->owner==owner && primitive->face_index==face) continue;
                float distance;
                if (ray_triangle(primitive->face,point,light,&distance)) return true;
            }
        } else {
            stack[top++]=node->left;
            stack[top++]=node->right;
        }
    }
    return false;
}
