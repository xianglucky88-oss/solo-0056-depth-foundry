#import "Viewer.h"
#include <math.h>

@implementation Viewer (Pointer)
- (void)mouseDragged:(NSEvent *)event {
    if ([self paintActive]) {
        NSPoint point=[self convertPoint:event.locationInWindow fromView:nil];
        [self extendStrokeTo:point];
        return;
    }
    yaw-=event.deltaX*.012f;
    pitch=fmaxf(-1.35f,fminf(1.35f,pitch+event.deltaY*.012f));
    [self refresh];
}
- (void)mouseDown:(NSEvent *)event {
    NSPoint point=[self convertPoint:event.locationInWindow fromView:nil];
    if ([self paintActive]) {
        [self beginStrokeAt:point];
        return;
    }
    selection=pick_owner(&frame,[self screenX:point],[self screenY:point]);
    [self syncMaterialPopup];
    [self refresh];
}
- (void)mouseUp:(NSEvent *)event {
    (void)event;
    [self endStroke];
}
- (void)scrollWheel:(NSEvent *)event {
    if ([self paintActive]) return; /* Framing is fixed while a paint session is open. */
    radius=fmaxf(1.4f,fminf(13,radius-event.scrollingDeltaY*.075f));
    [self refresh];
}
@end
