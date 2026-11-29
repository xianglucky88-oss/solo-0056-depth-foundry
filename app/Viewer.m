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
    if (selection) {
        const Object *object=&scene.objects[selection-1];
        self.status.stringValue=[NSString stringWithFormat:@"Selected · %s · opacity %d%%",
            object->name,(int)lroundf(object->opacity*100)];
        self.opacity_slider.enabled=YES;
        self.opacity_slider.doubleValue=object->opacity*100;
    } else {
        self.status.stringValue=@"Drag to orbit · Scroll to zoom · Click to select · Shift-click or right-click to pierce";
        self.opacity_slider.enabled=NO;
        self.opacity_slider.doubleValue=100;
    }
    self.needsDisplay = YES;
}
- (void)changeMode:(NSSegmentedControl *)sender {
    mode=(Mode)sender.selectedSegment;
    [self refresh];
}
- (void)changeOpacity:(NSSlider *)sender {
    if (!selection) return;
    scene.objects[selection-1].opacity=(float)sender.doubleValue/100.0f;
    [self refresh];
}
- (void)resetCamera:(id)sender {
    (void)sender;
    yaw=.37f; pitch=.33f; radius=5.8f; selection=0;
    [self refresh];
}
@end
