#include "foundry.h"

size_t clip_near(Triangle input,float near,Vec output[4]) {
    size_t count=0;
    for (int i=0;i<3;i++) {
        Vec a=input.v[i], b=input.v[(i+1)%3];
        bool a_in=a.z>=near, b_in=b.z>=near;
        if (a_in) output[count++]=a;
        if (a_in!=b_in) {
            float t=(near-a.z)/(b.z-a.z);
            Vec p=add(a,scale(subtract(b,a),t));
            p.z=near;
            output[count++]=p;
        }
    }
    return count;
}
