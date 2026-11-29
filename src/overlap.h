#ifndef OVERLAP_H
#define OVERLAP_H
#include "foundry.h"

typedef struct {
    size_t face_a;              /* indices into OverlapPlane.faces */
    size_t face_b;
    float point[6][2];          /* CCW polygon in the plane frame */
    int count;
} OverlapRegion;

typedef struct {
    Vec normal;                 /* canonical unit normal */
    float plane_d;              /* dot(normal, point) = plane_d */
    int axis;                   /* dropped world axis for the 2D frame */
    int comps[2];
    size_t *faces;              /* mesh face indices, f-line order */
    size_t face_count;
    OverlapRegion *regions;
    size_t region_count;
    float union_area;           /* square OBJ units, coverage >= 2 */
} OverlapPlane;

typedef struct {
    OverlapPlane *planes;
    size_t plane_count;
    size_t *face_group;         /* mesh face index -> plane index, SIZE_MAX if inactive */
    size_t face_count;
    size_t active_faces;
    float scale;                /* mesh coordinate span, for relative tolerances */
    float total_area;
} OverlapReport;

bool overlap_analyze(const Mesh *mesh, OverlapReport *report);
void overlap_destroy(OverlapReport *report);
size_t overlap_query(const OverlapReport *report, const Mesh *mesh, size_t visible_face,
                     Vec local_point, size_t *out_faces, size_t capacity);
#endif
