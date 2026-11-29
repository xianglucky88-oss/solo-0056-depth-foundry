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
    bool pierce=(event.type==NSEventTypeRightMouseDown)
        || (event.modifierFlags & NSEventModifierFlagShift);
    selection=pierce ? pierce_owner(&frame,&scene,x,y,selection) : pick_owner(&frame,&scene,x,y);
    [self refresh];
}
- (void)rightMouseDown:(NSEvent *)event { [self mouseDown:event]; }
- (void)scrollWheel:(NSEvent *)event {
    radius=fmaxf(1.4f,fminf(13,radius-event.scrollingDeltaY*.075f));
    [self refresh];
}
@end
