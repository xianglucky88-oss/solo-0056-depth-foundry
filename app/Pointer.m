#import "Viewer.h"
#include <math.h>

@implementation Viewer (Pointer)
- (void)mouseDragged:(NSEvent *)event {
    if (solo) return; /* standalone plate keeps its capture framing */
    yaw-=event.deltaX*.012f;
    pitch=fmaxf(-1.35f,fminf(1.35f,pitch+event.deltaY*.012f));
    [self refresh];
}
- (void)mouseDown:(NSEvent *)event {
    if (solo) return;
    NSPoint point=[self convertPoint:event.locationInWindow fromView:nil];
    selection=pick_owner(&frame,(int)floor(point.x*frame.width/self.bounds.size.width),(int)floor(point.y*frame.height/self.bounds.size.height));
    [self refresh];
}
- (void)scrollWheel:(NSEvent *)event {
    if (solo) return;
    radius=fmaxf(1.4f,fminf(13,radius-event.scrollingDeltaY*.075f));
    [self refresh];
}
@end
