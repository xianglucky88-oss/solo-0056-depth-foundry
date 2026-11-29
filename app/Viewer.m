#import "Viewer.h"

@implementation Viewer
- (instancetype)initWithFrame:(NSRect)bounds {
    if (!(self=[super initWithFrame:bounds])) return nil;
    if (!frame_init(&frame, 760, 480) || !sample_scene(&scene)) return nil;
    [self resetCamera:nil];
    return self;
}
- (void)dealloc { frame_destroy(&frame); scene_destroy(&scene); measure_reset(&measurement); }
- (BOOL)isFlipped { return YES; }
- (void)drawRect:(NSRect)dirty {
    [super drawRect:dirty];
    [FrameImage(&frame) drawInRect:self.bounds fromRect:NSZeroRect operation:NSCompositingOperationSourceOver fraction:1 respectFlipped:YES hints:nil];
}
- (Camera)currentCamera { return orbit(yaw,pitch,radius,1.6f); }
- (void)refresh {
    Camera camera=[self currentCamera];
    Measurement *active=measuring ? &measurement : NULL;
    render_measured(&frame,&scene,camera,mode,selection,active);
    self.status.stringValue=[self statusText];
    self.needsDisplay=YES;
}
- (NSString *)statusText {
    if (!measuring) {
        return selection ? [NSString stringWithFormat:@"Selected · %s",scene.objects[selection-1].name]
                         : @"Drag to orbit · Scroll to zoom · Click a surface to select";
    }
    NSUInteger set=(measurement.points[0].set?1:0)+(measurement.points[1].set?1:0);
    if (set==0) return @"Measure · click two visible surface points";
    if (set==1) return @"Measure · first point set, click the second surface point";
    if (measurement.reachable)
        return [NSString stringWithFormat:@"Measure · shortest surface path %.4f scene units",measurement.length];
    return @"Measure · no surface path connects these points (separate object, opening or unjoined seam)";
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
- (void)toggleMeasure:(NSButton *)sender {
    measuring=sender.state==NSControlStateValueOn;
    if (!measuring) measure_reset(&measurement);
    [self refresh];
}
- (void)clearMeasure:(id)sender {
    (void)sender;
    measure_reset(&measurement);
    [self refresh];
}
@end
