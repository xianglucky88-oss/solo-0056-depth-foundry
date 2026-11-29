#include "foundry.h"
#include <math.h>

static bool contains_point(const Hull *hull,DVec p,double eps) {
    for (size_t i=0;i<hull->count;i++)
        if (dlen(dsub(hull->points[i],p))<=eps) return true;
    return false;
}

static bool parallel(DVec a,DVec b,double eps) {
    return 1-fabs(ddot(dunit(a),dunit(b)))<=eps;
}

static bool contains_direction(const Hull *hull,DVec n,double eps) {
    for (size_t i=0;i<hull->normal_count;i++)
        if (parallel(n,hull->face_normals[i],eps)) return true;
    return false;
}

static bool contains_edge(const Hull *hull,DVec e,double eps) {
    for (size_t i=0;i<hull->edge_count;i++)
        if (parallel(e,hull->edges[i],eps)) return true;
    return false;
}

/* Build a convex hull representation for collision. The supplied primitives are
   convex solids (cube, box, plate, octahedron, imported convex meshes), so the
   unique mesh vertices form the hull vertex set; unique triangle edges give the
   edge-direction axes and unique triangle normals the face-normal axes. */
Hull mesh_hull(const Mesh *mesh) {
    Hull hull={0};
    const double point_eps=1e-9, dir_eps=1e-7;
    for (size_t f=0;f<mesh->count;f++) {
        for (int k=0;k<3;k++) {
            DVec p=dvec_of(mesh->faces[f].v[k]);
            if (hull.count<MAX_HULL && !contains_point(&hull,p,point_eps))
                hull.points[hull.count++]=p;
        }
        for (int k=0;k<3;k++) {
            DVec edge=dsub(dvec_of(mesh->faces[f].v[(k+1)%3]),
                           dvec_of(mesh->faces[f].v[k]));
            if (hull.edge_count<sizeof(hull.edges)/sizeof(*hull.edges) &&
                !contains_edge(&hull,edge,dir_eps))
                hull.edges[hull.edge_count++]=edge;
        }
        Vec fn=face_normal(mesh->faces[f]);
        DVec n=dvec_of(fn);
        if (hull.normal_count<MAX_HULL && !contains_direction(&hull,n,dir_eps))
            hull.face_normals[hull.normal_count++]=dunit(n);
    }
    return hull;
}
