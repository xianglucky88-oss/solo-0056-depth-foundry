#include "foundry.h"
#include <math.h>

#define EPS_AXIS 1e-12
#define EPS_GAP 1e-9
#define EPS_TIME 1e-9
#define MAX_AXES 160

bool triangle_nonzero(DVec a[3]) {
    DVec normal=dcross(dsub(a[1],a[0]),dsub(a[2],a[0]));
    return ddot(normal,normal)>1e-20;
}

static void hull_interval(const DVec *points,size_t count,DVec n,
                          double *lo,double *hi) {
    *lo=*hi=ddot(n,points[0]);
    for (size_t i=1;i<count;i++) {
        double p=ddot(n,points[i]);
        if (p<*lo) *lo=p;
        if (p>*hi) *hi=p;
    }
}

static void add_axis(DVec axes[],size_t *count,DVec n) {
    if (ddot(n,n)<=EPS_AXIS) return;
    n=dunit(n);
    for (size_t i=0;i<*count;i++)
        if (1-fabs(ddot(n,axes[i]))<=1e-9) return;     /* already present */
    if (*count<MAX_AXES) axes[(*count)++]=n;
}

/* Swept separating-axis test between two convex solids. Candidate axes are the
   face normals of both hulls and the cross products of every pair of their edge
   directions. Time is the sweep parameter over the displacement in [0,1].
   Closed projected intervals make face, edge and vertex contacts count; a thin
   solid still separates the mover, so a sweep cannot tunnel through it. */
double swept_hull(const DVec moving[],size_t mc,const DVec edge_m[],size_t mec,
                  const DVec face_m[],size_t fnc_m,
                  const DVec stationary[],size_t sc,const DVec edge_s[],size_t sec,
                  const DVec face_s[],size_t fnc_s,
                  DVec velocity,double limit,bool *touching,bool *reaches) {
    (void)mc; (void)sc;
    DVec axes[MAX_AXES];
    size_t count=0;
    for (size_t i=0;i<fnc_m;i++) add_axis(axes,&count,face_m[i]);
    for (size_t i=0;i<fnc_s;i++) add_axis(axes,&count,face_s[i]);
    for (size_t i=0;i<mec && count<MAX_AXES;i++)
        for (size_t j=0;j<sec && count<MAX_AXES;j++)
            add_axis(axes,&count,dcross(edge_m[i],edge_s[j]));

    double enter=0, exit_t=limit;
    *touching=true;
    *reaches=true;
    for (size_t k=0;k<count;k++) {
        DVec n=axes[k];
        double min_a,max_a,min_b,max_b;
        hull_interval(moving,mc,n,&min_a,&max_a);
        hull_interval(stationary,sc,n,&min_b,&max_b);
        double speed=ddot(n,velocity);
        double gap_low=min_b-max_a;                 /* >0: mover below */
        double gap_high=min_a-max_b;                /* >0: mover above */
        if (gap_low>EPS_GAP || gap_high>EPS_GAP) *touching=false;

        if (fabs(speed)<=EPS_AXIS) {
            if (gap_low>EPS_GAP || gap_high>EPS_GAP) *reaches=false;
            continue;
        }
        double t_enter, t_exit;
        if (speed>0) {
            t_enter=gap_low>EPS_GAP ? gap_low/speed : 0;
            t_exit=-gap_high/speed;
        } else {
            t_enter=gap_high>EPS_GAP ? -gap_high/speed : 0;
            t_exit=gap_low/speed;
        }
        if (t_enter>enter) enter=t_enter;
        if (t_exit<exit_t) exit_t=t_exit;
    }
    if (enter>exit_t+EPS_TIME || enter>limit+EPS_TIME) *reaches=false;
    return enter;
}
