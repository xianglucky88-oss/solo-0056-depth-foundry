#import "Viewer.h"

@implementation Viewer
- (instancetype)initWithFrame:(NSRect)bounds {
    if (!(self=[super initWithFrame:bounds])) return nil;
    if (!frame_init(&frame, 760, 480) || !sample_scene(&scene)) return nil;
    inspect=false;
    crease_degrees=30.0f;
    [self resetCamera:nil];
    return self;
}
- (void)dealloc { frame_destroy(&frame); scene_destroy(&scene); }
- (BOOL)isFlipped { return YES; }
- (void)drawRect:(NSRect)dirty {
    [super drawRect:dirty];
    [FrameImage(&frame) drawInRect:self.bounds fromRect:NSZeroRect operation:NSCompositingOperationSourceOver fraction:1 respectFlipped:YES hints:nil];
}
- (NSString *)edgeSummary {
    Object *object=&scene.objects[selection-1];
    mesh_ensure_edges(&object->mesh);
    size_t boundary=edge_count_class(&object->mesh,EDGE_BOUNDARY,crease_degrees);
    size_t crease=edge_count_class(&object->mesh,EDGE_CREASE,crease_degrees);
    size_t clustered=edge_count_class(&object->mesh,EDGE_NONMANIFOLD,crease_degrees);
    return [NSString stringWithFormat:@"Edges · open/broken %zu · creases %zu · 3+ faces %zu",boundary,crease,clustered];
}
- (void)refresh {
    render(&frame,&scene,orbit(yaw,pitch,radius,1.6f),mode,selection,inspect,crease_degrees);
    if (selection) {
        NSString *base=[NSString stringWithFormat:@"Selected · %s",scene.objects[selection-1].name];
        self.status.stringValue = inspect ? [NSString stringWithFormat:@"%@ · %@",base,[self edgeSummary]] : base;
    } else {
        self.status.stringValue=@"Drag to orbit · Scroll to zoom · Click a surface to select";
    }
    self.needsDisplay = YES;
}
- (void)changeMode:(NSSegmentedControl *)sender {
    mode=(Mode)sender.selectedSegment;
    [self refresh];
}
- (void)toggleInspect:(NSButton *)sender {
    inspect=(sender.state==NSControlStateValueOn);
    [self refresh];
}
- (void)changeCrease:(NSSlider *)sender {
    crease_degrees=sender.floatValue;
    NSView *label=[self.window.contentView viewWithTag:77];
    if ([label isKindOfClass:NSTextField.class])
        ((NSTextField *)label).stringValue=[NSString stringWithFormat:@"Crease %.0f°",crease_degrees];
    [self refresh];
}
- (void)resetCamera:(id)sender {
    (void)sender;
    yaw=.37f; pitch=.33f; radius=5.8f; selection=0;
    [self refresh];
}
@end
