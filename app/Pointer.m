#import "Viewer.h"
#include <math.h>

@implementation Viewer (Pointer)
- (void)mouseDragged:(NSEvent *)event {
    yaw-=event.deltaX*.012f;
    pitch=fmaxf(-1.35f,fminf(1.35f,pitch+event.deltaY*.012f));
    [self refresh];
}
- (void)mouseDown:(NSEvent *)event {
    NSPoint point=[self convertPoint:event.locationInWindow fromView:nil];
    int x=(int)floor(point.x*frame.width/self.bounds.size.width);
    int y=(int)floor(point.y*frame.height/self.bounds.size.height);
    if (!measuring) {
        selection=pick_owner(&frame,x,y);
        [self refresh];
        return;
    }
    [self handleSurfaceClick:event atX:x y:y];
}
- (void)handleSurfaceClick:(NSEvent *)event atX:(int)x y:(int)y {
    (void)event;
    Camera camera=[self currentCamera];
    PickHit hit=ray_pick(&scene,&frame,camera,x,y);
    if (!hit.hit) return; /* 点背景或未命中：已取的点保持不变 */
    MeasurePoint mp={0};
    mp.set=true; mp.owner=hit.owner; mp.face=hit.face; mp.world=hit.point;
    mp.local=world_to_local(&scene.objects[hit.owner-1],hit.point);
    if (!measurement.points[0].set || (measurement.points[0].set && measurement.points[1].set)) {
        /* 第一次取点，或两点已齐后再次点击：重新开始一轮测量 */
        measure_reset(&measurement);
        measurement.points[0]=mp;
    } else {
        measurement.points[1]=mp;
        measure_compute(&measurement,&scene);
    }
    [self refresh];
}
- (void)scrollWheel:(NSEvent *)event {
    radius=fmaxf(1.4f,fminf(13,radius-event.scrollingDeltaY*.075f));
    [self refresh];
}
@end
