#include "foundry.h"

/*
 * 同一网格内两个彼此不相交的嵌套闭壳：外层实心立方壳 + 内层反向立方壳。
 * 剖切时截面按奇偶规则由外向内交替：外壳截面（实体）-> 空腔不填 -> 内壳截面。
 * 内壳采用反向绕序，法线朝空腔，仅用于背面剔除下的内壁可见性。
 */
static bool box(Mesh *mesh,float half,bool inward) {
    Vec v[8];
    int idx=0;
    for (int z=-1;z<=1;z+=2) for (int y=-1;y<=1;y+=2) for (int x=-1;x<=1;x+=2)
        v[idx++]=(Vec){x*half,y*half,z*half};
    const int quads[][4]={{0,3,2,1},{4,5,6,7},{0,4,7,3},{1,2,6,5},{3,7,6,2},{0,1,5,4}};
    for (size_t i=0;i<sizeof(quads)/sizeof(*quads);i++) {
        const int *p=quads[i];
        if (inward) {
            if (!mesh_push(mesh,(Triangle){{v[p[0]],v[p[2]],v[p[1]]}})) return false;
            if (!mesh_push(mesh,(Triangle){{v[p[0]],v[p[3]],v[p[2]]}})) return false;
        } else {
            if (!mesh_push(mesh,(Triangle){{v[p[0]],v[p[1]],v[p[2]]}})) return false;
            if (!mesh_push(mesh,(Triangle){{v[p[0]],v[p[2]],v[p[3]]}})) return false;
        }
    }
    return true;
}

bool mesh_hollow_cube(Mesh *mesh) {
    return box(mesh,1.0f,false) && box(mesh,0.52f,true);
}
