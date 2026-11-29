#include "foundry.h"
#include <math.h>

#define EPS_TIME 1e-9
#define CONTACT_TOL 1e-5          /* scene units, per the assembly tolerance */

typedef struct { bool touching; double entry; } Contact;

static bool in_subtree(const Scene *scene,size_t root,size_t node) {
    return node==root || node_is_ancestor(scene,root,node);
}

/* World-space hull vertices, edge directions and face normals of one node.
   Directions are mapped through the linear part of the world transform, so the
   SAT axes follow rotated and non-uniformly scaled parts. */
static void world_hull(const Scene *scene,size_t id,DVec points[],DVec edges[],
                       DVec normals[],size_t *pc,size_t *ec,size_t *nc) {
    const Node *node=&scene->nodes[id];
    *pc=node->hull.count;
    for (size_t i=0;i<*pc;i++) points[i]=xform_point(node->world,node->hull.points[i]);
    *ec=node->hull.edge_count;
    for (size_t i=0;i<*ec;i++) edges[i]=xform_vector(node->world,node->hull.edges[i]);
    *nc=node->hull.normal_count;
    for (size_t i=0;i<*nc;i++)
        normals[i]=dunit(xform_vector(node->world,node->hull.face_normals[i]));
}

TrialResult scene_trial(Scene *scene,size_t node,int axis,double distance) {
    TrialResult result={0};
    if (node>=scene->count || !scene->nodes[node].active ||
        axis<0 || axis>=3 || distance==0) { result.contact=true; return result; }
    scene_update(scene);
    DVec direction=node_axis(scene,node,axis);
    if (dlen(direction)<=1e-12) { result.contact=true; return result; }
    DVec velocity=dmul(direction,distance);         /* full displacement, t in [0,1] */

    Contact info[MAX_NODES];
    for (size_t i=0;i<scene->count;i++) info[i]=(Contact){false,INFINITY};

    double earliest=INFINITY;
    bool any_touch=false, any_reach=false;

    for (size_t mv=0;mv<scene->count;mv++) {
        if (!scene->nodes[mv].active || !in_subtree(scene,node,mv)) continue;
        DVec mp[MAX_HULL], me[MAX_HULL*3], mn[MAX_HULL];
        size_t mpc,mec,mnc;
        world_hull(scene,mv,mp,me,mn,&mpc,&mec,&mnc);
        if (mpc==0) continue;

        for (size_t ext=0;ext<scene->count;ext++) {
            Node *other=&scene->nodes[ext];
            if (!other->active || in_subtree(scene,node,ext)) continue;
            DVec sp[MAX_HULL], se[MAX_HULL*3], sn[MAX_HULL];
            size_t spc,sec,snc;
            world_hull(scene,ext,sp,se,sn,&spc,&sec,&snc);
            if (spc==0) continue;

            bool touching,reaches;
            double enter=swept_hull(mp,mpc,me,mec,mn,mnc,
                                    sp,spc,se,sec,sn,snc,
                                    velocity,1,&touching,&reaches);
            if (touching) { info[ext].touching=true; any_touch=true; }
            if (reaches && enter<=1+EPS_TIME) {
                any_reach=true;
                if (enter<info[ext].entry) info[ext].entry=enter;
                if (enter<earliest) earliest=enter;
            }
        }
    }

    if (any_touch) {
        /* Already touching an outside object: keep position and name it. */
        result.contact=true;
        result.already=true;
        result.distance=0;
        for (size_t i=0;i<scene->count && result.hit_count<MAX_HIT;i++)
            if (info[i].touching) result.hit[result.hit_count++]=i;
        return result;
    }
    if (!any_reach || earliest>1+EPS_TIME) {
        result.traveled_full=true;
        result.distance=distance;
        return result;
    }
    result.contact=true;
    result.distance=earliest*distance;             /* stop exactly at first contact */
    /* Group every object whose contact lies within CONTACT_TOL scene units. */
    for (size_t i=0;i<scene->count && result.hit_count<MAX_HIT;i++) {
        if (info[i].entry>1+EPS_TIME) continue;
        double gap=fabs((info[i].entry-earliest)*distance);
        if (gap<=CONTACT_TOL) result.hit[result.hit_count++]=i;
    }
    return result;
}

bool trial_apply(Scene *scene,const TrialResult *result,size_t node,int axis,double distance) {
    if (result->already) return false;
    double move=result->contact ? result->distance : distance;
    if (move==0) return false;
    return edit_translate(scene,node,axis,move);
}
