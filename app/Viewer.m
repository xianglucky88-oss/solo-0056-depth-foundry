#import "Viewer.h"
#include <math.h>

@implementation Viewer
- (instancetype)initWithFrame:(NSRect)bounds {
    if (!(self=[super initWithFrame:bounds])) return nil;
    if (!frame_init(&frame, 760, 480) || !sample_scene(&scene)) return nil;
    selection=-1; axis=0;
    [self resetCamera:nil];
    return self;
}
- (void)dealloc { frame_destroy(&frame); scene_destroy(&scene); }
- (BOOL)isFlipped { return YES; }
- (void)drawRect:(NSRect)dirty {
    [super drawRect:dirty];
    [FrameImage(&frame) drawInRect:self.bounds fromRect:NSZeroRect operation:NSCompositingOperationSourceOver fraction:1 respectFlipped:YES hints:nil];
}
- (void)notify:(NSString *)message { self.status.stringValue=message; }
- (void)refresh {
    camera=orbit(yaw,pitch,radius,1.6);
    render(&frame,&scene,camera,mode,
           selection>=0 ? (uint16_t)(selection+1) : 0);
    if (selection>=0)
        [self notify:[NSString stringWithFormat:@"Selected · %s · axis %ld",
                      scene.nodes[selection].name,(long)(axis+1)]];
    else
        [self notify:@"Drag to orbit · Scroll to zoom · Click a surface to select"];
    self.needsDisplay=YES;
}
- (void)changeMode:(NSSegmentedControl *)sender { mode=(Mode)sender.selectedSegment; [self refresh]; }
- (void)setAxis:(NSSegmentedControl *)sender { axis=sender.selectedSegment; [self refresh]; }
- (void)resetCamera:(id)sender {
    (void)sender;
    yaw=.37; pitch=.33; radius=5.8;
    /* Camera reset never alters the assembly: the same scene graph is redrawn. */
    [self refresh];
}
- (void)reparent:(id)sender {
    (void)sender;
    if (selection<0) { [self notify:@"Select a part before changing its parent."]; return; }
    NSPoint point=[self.window mouseLocationOutsideOfEventStream];
    point=[self convertPoint:point fromView:nil];
    int px=(int)floor(point.x*frame.width/self.bounds.size.width);
    int py=(int)floor(point.y*frame.height/self.bounds.size.height);
    size_t picked=pick_ray(&scene,camera_ray(&camera,&frame,px,py));
    if (picked==(size_t)-1) { [self notify:@"Click the intended new parent surface after pressing Attach."]; return; }
    size_t target=picked;
    if (target==(size_t)selection || node_is_ancestor(&scene,(size_t)selection,target)) {
        [self notify:@"Cannot attach an object under itself or one of its descendants."];
        return;
    }
    if (scene_reparent(&scene,(size_t)selection,(int)target))
        [self notify:[NSString stringWithFormat:@"Attached %s under %s; shapes and edit origins unchanged.",
                      scene.nodes[selection].name,scene.nodes[target].name]];
    else
        [self notify:@"Attach rejected; hierarchy and appearance are unchanged."];
    [self refresh];
}
- (void)detach:(id)sender {
    (void)sender;
    if (selection<0) { [self notify:@"Select a part before detaching it."]; return; }
    if (scene_detach(&scene,(size_t)selection))
        [self notify:[NSString stringWithFormat:@"Detached %s to the scene root without moving it.",
                      scene.nodes[selection].name]];
    else
        [self notify:@"That part is already a root object."];
    [self refresh];
}
- (void)trialMove:(id)sender {
    if (selection<0) { [self notify:@"Select a part before a trial move."]; return; }
    double distance=[sender tag]==1 ? 2.0 : -2.0;
    TrialResult result=scene_trial(&scene,(size_t)selection,(int)axis,distance);
    if (result.already) {
        NSMutableString *names=[NSMutableString stringWithString:@"Already in contact with: "];
        for (size_t i=0;i<result.hit_count;i++)
            [names appendFormat:@"%s%s",i?", ":"",scene.nodes[result.hit[i]].name];
        [names appendString:@". Position kept."];
        [self notify:names]; [self refresh]; return;
    }
    if (!result.contact) {
        trial_apply(&scene,&result,(size_t)selection,(int)axis,distance);
        [self notify:@"No outside object was reached; the whole branch traveled the full distance."];
    } else {
        trial_apply(&scene,&result,(size_t)selection,(int)axis,distance);
        NSMutableString *names=[NSMutableString stringWithString:@"First contact with: "];
        for (size_t i=0;i<result.hit_count;i++)
            [names appendFormat:@"%s%s",i?", ":"",scene.nodes[result.hit[i]].name];
        [names appendFormat:@" · stopped %.6g units along axis %ld.",result.distance,(long)(axis+1)];
        [self notify:names];
    }
    [self refresh];
}
@end
