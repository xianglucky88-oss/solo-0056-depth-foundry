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
    selection=pick_owner(&frame,(int)floor(point.x*frame.width/self.bounds.size.width),(int)floor(point.y*frame.height/self.bounds.size.height));
    [self refresh];
}
- (void)scrollWheel:(NSEvent *)event {
    radius=fmaxf(1.4f,fminf(13,radius-event.scrollingDeltaY*.075f));
    [self refresh];
}
@end
