#import "Viewer.h"
#include <math.h>

static Vec SceneTarget(void) { return (Vec){0,.65f,0}; }

/* The point the camera is currently looking at: the scene target projected
   onto the view axis. This equals the scene target for ordinary views, so
   dragging behaves as before, and keeps recovery shots stable. */
static Vec OrbitPivot(Camera camera) {
    Vec target=SceneTarget();
    float along=dot(subtract(target,camera.eye),camera.forward);
    if (along<1e-4f) return target;
    return add(camera.eye,scale(camera.forward,along));
}

@implementation Viewer (Pointer)
- (void)mouseDragged:(NSEvent *)event {
    if (checkpoint.active) checkpoint_update(&checkpoint,&scene);
    Vec pivot=OrbitPivot(camera);
    Vec delta=subtract(camera.eye,pivot);
    float radius=sqrtf(dot(delta,delta));
    if (radius<1e-6f) return;
    float yaw=atan2f(delta.x,delta.z);
    if (fabsf(delta.x)<1e-5f && fabsf(delta.z)<1e-5f) yaw=atan2f(camera.right.x,camera.right.z)+1.5707963f;
    float pitch=asinf(fmaxf(-1,fminf(1,delta.y/radius)));
    yaw-=event.deltaX*.012f;
    pitch=fmaxf(-1.35f,fminf(1.35f,pitch+event.deltaY*.012f));
    camera=orbit_about(pivot,yaw,pitch,radius,camera.zoom);
    [self refresh];
}
- (void)mouseDown:(NSEvent *)event {
    NSPoint point=[self convertPoint:event.locationInWindow fromView:nil];
    int px=(int)floor(point.x*frame.width/self.bounds.size.width);
    int py=(int)floor(point.y*frame.height/self.bounds.size.height);
    selection=pick_owner(&frame,px,py);
    checkpoint_record(&checkpoint,&scene,camera,&frame,px,py);
    [self refresh];
}
- (void)scrollWheel:(NSEvent *)event {
    Vec pivot=OrbitPivot(camera);
    Vec delta=subtract(camera.eye,pivot);
    float radius=sqrtf(dot(delta,delta));
    if (radius<1e-6f) return;
    float next=fmaxf(1.4f,fminf(13,radius-event.scrollingDeltaY*.075f));
    camera.eye=add(pivot,scale(delta,next/radius));
    [self refresh];
}
@end
