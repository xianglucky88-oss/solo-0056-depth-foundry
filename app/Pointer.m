#import "Viewer.h"
#include <math.h>

@implementation Viewer (Pointer)
- (BOOL)acceptsFirstResponder { return YES; }
- (void)mouseDragged:(NSEvent *)event {
    yaw-=event.deltaX*.012;
    pitch=fmax(-1.35,fmin(1.35,pitch+event.deltaY*.012));
    [self refresh];
}
- (void)mouseDown:(NSEvent *)event {
    NSPoint point=[self convertPoint:event.locationInWindow fromView:nil];
    int px=(int)floor(point.x*frame.width/self.bounds.size.width);
    int py=(int)floor(point.y*frame.height/self.bounds.size.height);
    /* Geometry-based ray picking: follows the live hierarchy, including
       back-facing and off-screen surfaces, and counts edge/vertex hits. */
    Ray ray=camera_ray(&camera,&frame,px,py);
    size_t picked=pick_ray(&scene,ray);
    selection=picked==(size_t)-1 ? -1 : (NSInteger)picked;
    [self refresh];
}
- (void)scrollWheel:(NSEvent *)event {
    radius=fmax(1.4,fmin(13,radius-event.scrollingDeltaY*.075));
    [self refresh];
}
- (void)keyDown:(NSEvent *)event {
    if (selection<0) { [super keyDown:event]; return; }
    size_t node=(size_t)selection; int ax=(int)axis; unichar c=event.characters.length?[event.characters characterAtIndex:0]:0;
    switch (c) {
        case 'x': axis=0; break; case 'y': axis=1; break; case 'z': axis=2; break;
        case 'g': edit_translate(&scene,node,ax,0.25); break;
        case 'G': edit_translate(&scene,node,ax,-0.25); break;
        case 'r': edit_rotate(&scene,node,ax,0.15); break;
        case 'R': edit_rotate(&scene,node,ax,-0.15); break;
        case 's':
            if (!edit_scale_axis(&scene,node,ax,1.1)) [self notify:@"Scale factor must stay positive."];
            break;
        case 'S': edit_scale_axis(&scene,node,ax,1/1.1); break;
        case 'd': scene_detach(&scene,node); break;
        default: [super keyDown:event]; return;
    }
    [self refresh];
}
@end
