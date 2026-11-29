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
    int px=(int)floor(point.x*frame.width/self.bounds.size.width);
    int py=(int)floor(point.y*frame.height/self.bounds.size.height);
    selection=pick_owner(&frame,px,py);
    /* 点到可见截面时仍选中原物件，但标记命中的是截面而非原有外壁 */
    picked_cap=selection!=0 && pick_cap(&frame,px,py);
    [self refresh];
}
- (void)scrollWheel:(NSEvent *)event {
    radius=fmaxf(1.4f,fminf(13,radius-event.scrollingDeltaY*.075f));
    [self refresh];
}
@end
