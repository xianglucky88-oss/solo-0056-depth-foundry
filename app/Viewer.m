#import "Viewer.h"

@implementation Viewer
- (instancetype)initWithFrame:(NSRect)bounds {
    if (!(self=[super initWithFrame:bounds])) return nil;
    if (!frame_init(&frame, 760, 480) || !sample_scene(&scene)) return nil;
    [self resetCamera:nil];
    return self;
}
- (void)dealloc { frame_destroy(&frame); scene_destroy(&scene); }
- (BOOL)isFlipped { return YES; }
- (void)drawRect:(NSRect)dirty {
    [super drawRect:dirty];
    [FrameImage(&frame) drawInRect:self.bounds fromRect:NSZeroRect operation:NSCompositingOperationSourceOver fraction:1 respectFlipped:YES hints:nil];
}
- (void)refresh {
    render(&frame,&scene,orbit(yaw,pitch,radius,1.6f),mode,selection);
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
- (Camera)currentCamera {
    return orbit(yaw,pitch,radius,1.6f);
}
@end
