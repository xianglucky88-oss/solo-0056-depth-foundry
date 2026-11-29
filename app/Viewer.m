#import "Viewer.h"
#include <math.h>

@implementation Viewer
- (instancetype)initWithFrame:(NSRect)bounds {
    if (!(self=[super initWithFrame:bounds])) return nil;
    if (!frame_init(&frame, 760, 480) || !sample_scene(&scene)) return nil;
    checkpoint_clear(&checkpoint);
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
    render(&frame,&scene,camera,mode,selection);
    if (checkpoint.active && checkpoint.object<scene.count) {
        NSMutableString *text=[NSMutableString stringWithFormat:@"Checkpoint · %s · %s",scene.objects[checkpoint.object].name,checkpoint.group];
        if (selection) [text appendFormat:@" · Selected · %s",scene.objects[selection-1].name];
        self.status.stringValue=text;
    } else if (selection) {
        self.status.stringValue=[NSString stringWithFormat:@"Selected · %s",scene.objects[selection-1].name];
    } else {
        self.status.stringValue=@"Drag to orbit · Scroll to zoom · Click an inspect_ surface to set a checkpoint";
    }
    self.needsDisplay=YES;
}
- (void)changeMode:(NSSegmentedControl *)sender {
    mode=(Mode)sender.selectedSegment;
    [self refresh];
}
- (void)resetCamera:(id)sender {
    (void)sender;
    camera=orbit(.37f,.33f,5.8f,1.6f);
    selection=0;
    checkpoint_clear(&checkpoint);
    [self refresh];
}
- (void)findCheckpoint:(id)sender {
    (void)sender;
    if (!checkpoint.active) {
        Alert(self.window,@"No inspection checkpoint has been recorded yet. Click an inspect_ surface first.");
        return;
    }
    if (!checkpoint_update(&checkpoint,&scene)) {
        Alert(self.window,@"The checkpoint's inspect_ group is no longer valid in this scene.");
        return;
    }
    Camera candidate=camera;
    if (checkpoint_recover(&scene,&checkpoint,&candidate)) {
        camera=candidate;
        [self refresh];
    } else {
        Alert(self.window,@"Could not find a visible angle for the checkpoint within 90 degrees. The camera and checkpoint were kept.");
    }
}
@end
