#import "Viewer.h"
#include <math.h>

#define DEFAULT_LIGHT_YAW -0.927295f
#define DEFAULT_LIGHT_PITCH 1.012197f

@implementation Viewer
- (instancetype)initWithFrame:(NSRect)bounds {
    if (!(self=[super initWithFrame:bounds])) return nil;
    if (!frame_init(&frame, 760, 480) || !sample_scene(&scene)) return nil;
    light_yaw=DEFAULT_LIGHT_YAW;
    light_pitch=DEFAULT_LIGHT_PITCH;
    shadows=false;
    [self resetCamera:nil];
    return self;
}
- (void)dealloc {
    frame_destroy(&frame);
    shadow_accel_destroy(&accel);
    scene_destroy(&scene);
}
- (BOOL)isFlipped { return YES; }
- (void)drawRect:(NSRect)dirty {
    [super drawRect:dirty];
    [FrameImage(&frame) drawInRect:self.bounds fromRect:NSZeroRect operation:NSCompositingOperationSourceOver fraction:1 respectFlipped:YES hints:nil];
}
- (void)rebuildAccel {
    shadow_accel_destroy(&accel);
    if (!shadow_accel_build(&accel,&scene)) shadow_accel_destroy(&accel);
}
- (void)refresh {
    Vec light=light_direction(light_yaw,light_pitch);
    render(&frame,&scene,&accel,orbit(yaw,pitch,radius,1.6f),mode,selection,shadows,light);
    self.status.stringValue = selection ? [NSString stringWithFormat:@"Selected · %s",scene.objects[selection-1].name] : @"Drag to orbit · Scroll to zoom · Click a surface to select";
    self.needsDisplay = YES;
}
- (void)changeMode:(NSSegmentedControl *)sender {
    mode=(Mode)sender.selectedSegment;
    [self refresh];
}
- (void)resetCamera:(id)sender {
    (void)sender;
    yaw=.37f; pitch=.33f; radius=5.8f; selection=0;
    [self refresh];
}
- (void)toggleShadows:(NSButton *)sender {
    shadows=(sender.state==NSControlStateValueOn);
    [self refresh];
}
- (void)rotateLight:(NSButton *)sender {
    const float step=.12f;
    switch (sender.tag) {
        case 0: light_yaw-=step; break;
        case 1: light_yaw+=step; break;
        case 2: light_pitch=fmaxf(-1.45f,fminf(1.45f,light_pitch-step)); break;
        default: light_pitch=fmaxf(-1.45f,fminf(1.45f,light_pitch+step)); break;
    }
    [self refresh];
}
@end
