#import "Viewer.h"
#import "overlap_view.h"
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
    if (inspecting && overlap_ready && selection) {
        Camera camera=orbit(yaw,pitch,radius,1.6f);
        picked_count=overlap_pick(&frame,&scene.objects[selection-1],selection,
                                  &overlap,camera,px,py,picked_faces,
                                  sizeof(picked_faces)/sizeof(*picked_faces));
        [self refresh];
        return;
    }
    if (inspecting) { picked_count=0; [self refresh]; return; }
    selection=pick_owner(&frame,px,py);
    [self refresh];
}
- (void)scrollWheel:(NSEvent *)event {
    radius=fmaxf(1.4f,fminf(13,radius-event.scrollingDeltaY*.075f));
    [self refresh];
}
@end
