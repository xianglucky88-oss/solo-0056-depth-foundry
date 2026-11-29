#include "foundry.h"
#include <stdio.h>

static void dump(const char *name,Mesh *mesh,ClipPlane p) {
    Loops loops;
    section_loops(mesh,p,&loops);
    printf("%s: loops=%zu\n",name,loops.count);
    for (size_t l=0;l<loops.count;l++) {
        printf("  loop %zu points=%zu:",l,loops.loops[l].count);
        for (size_t i=0;i<loops.loops[l].count && i<8;i++)
            printf(" (%.3f,%.3f,%.3f)",loops.loops[l].points[i].x,loops.loops[l].points[i].y,loops.loops[l].points[i].z);
        printf("\n");
    }
    loops_destroy(&loops);
}

int main(void) {
    Mesh cube={0}; mesh_cube(&cube);
    ClipPlane mid={.point={0,0,0},.normal={1,0,0},.active=true,.flip=false};
    /* 直接数横跨面与交点 */
    int straddle=0;
    for (size_t f=0;f<cube.count;f++) {
        Triangle t=cube.faces[f];
        float d[3]; int side[3],cross=0;
        for (int i=0;i<3;i++){d[i]=dot(subtract(t.v[i],mid.point),mid.normal);side[i]=d[i]>1e-6f?1:(d[i]<-1e-6f?-1:0);}
        for (int i=0;i<3;i++){int j=(i+1)%3;if(side[i]&&side[j]&&side[i]!=side[j])cross++;}
        if (cross>=2) {
            straddle++;
            printf("face %zu cross=%d sides=%d%d%d verts=(%.1f,%.1f,%.1f)(%.1f,%.1f,%.1f)(%.1f,%.1f,%.1f)\n",
                f,cross,side[0],side[1],side[2],
                t.v[0].x,t.v[0].y,t.v[0].z,t.v[1].x,t.v[1].y,t.v[1].z,t.v[2].x,t.v[2].y,t.v[2].z);
        }
    }
    printf("straddle faces=%d total faces=%zu\n",straddle,cube.count);
    dump("cube mid x=0",&cube,mid);
    ClipPlane graze={.point={1,0,0},.normal={1,0,0},.active=true,.flip=false};
    dump("cube graze x=1",&cube,graze);

    Mesh hollow={0}; mesh_hollow_cube(&hollow);
    dump("hollow mid",&hollow,mid);

    /* open shell: remove +x face (group 3), cut through middle so opening crosses plane?
       opening at x=+1, plane x=0 -> opening fully on removed side. Instead remove +y face (group 4) */
    Mesh open={0};
    for (size_t i=0;i+1<cube.count;i+=2) {
        size_t group=i/2;
        if (group==4) continue; /* remove +y face */
        mesh_push(&open,cube.faces[i]);
        mesh_push(&open,cube.faces[i+1]);
    }
    dump("open shell (no +y face)",&open,mid);
    mesh_destroy(&cube); mesh_destroy(&hollow); mesh_destroy(&open);
    return 0;
}
