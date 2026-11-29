#import "Viewer.h"
#import "overlap_view.h"

@implementation Viewer
- (instancetype)initWithFrame:(NSRect)bounds {
    if (!(self=[super initWithFrame:bounds])) return nil;
    if (!frame_init(&frame, 880, 480) || !sample_scene(&scene)) return nil;
    inspecting=false;
    overlap_ready=false;
    picked_count=0;
    [self resetCamera:nil];
    return self;
}
- (void)dealloc {
    if (overlap_ready) overlap_destroy(&overlap);
    frame_destroy(&frame);
    scene_destroy(&scene);
}
- (BOOL)isFlipped { return YES; }
- (void)drawRect:(NSRect)dirty {
    [super drawRect:dirty];
    [FrameImage(&frame) drawInRect:self.bounds fromRect:NSZeroRect operation:NSCompositingOperationSourceOver fraction:1 respectFlipped:YES hints:nil];
}
- (NSString *)overlapStatus {
    if (picked_count==0)
        return [NSString stringWithFormat:@"Overlap check · %s · overlapping area %.6f sq units · click a mark to list source faces",
                scene.objects[selection-1].name, overlap.total_area];
    NSMutableString *list=[NSMutableString string];
    for (size_t i=0;i<picked_count;i++) {
        if (i) [list appendString:@", "];
        [list appendFormat:@"%zu", picked_faces[i]+1];
    }
    return [NSString stringWithFormat:@"Overlap check · %s · source faces at this point: %@ · total area %.6f sq units",
            scene.objects[selection-1].name, list, overlap.total_area];
}
- (void)refresh {
    if (selection>scene.count) selection=0;
    Camera camera=orbit(yaw,pitch,radius,1.6f);
    render(&frame,&scene,camera,mode,inspecting ? 0 : selection);
    if (inspecting && overlap_ready && selection)
        overlap_overlay(&frame,&scene.objects[selection-1],selection,&overlap,camera);
    if (inspecting && overlap_ready && selection) self.status.stringValue=[self overlapStatus];
    else if (inspecting) self.status.stringValue=@"Overlap check · select an object first";
    else self.status.stringValue = selection ? [NSString stringWithFormat:@"Selected · %s",scene.objects[selection-1].name] : @"Drag to orbit · Scroll to zoom · Click a surface to select";
    self.needsDisplay = YES;
}
- (void)changeMode:(NSSegmentedControl *)sender {
    mode=(Mode)sender.selectedSegment;
    [self refresh];
}
- (void)resetCamera:(id)sender {
    (void)sender;
    yaw=.37f; pitch=.33f; radius=5.8f;
    if (!inspecting) selection=0;
    picked_count=0;
    [self refresh];
}
- (void)toggleOverlap:(NSButton *)sender {
    if (!inspecting) {
        if (!selection) {
            Alert(self.window,@"Select a triangle mesh first, then start the overlap check.");
            return;
        }
        OverlapReport next;
        if (!overlap_analyze(&scene.objects[selection-1].mesh,&next)) {
            Alert(self.window,@"Could not analyze the selected mesh.");
            return;
        }
        if (overlap_ready) overlap_destroy(&overlap);
        overlap=next;
        overlap_ready=true;
        inspecting=true;
        picked_count=0;
        sender.title=@"Exit overlap check";
    } else {
        inspecting=false;
        picked_count=0;
        if (overlap_ready) { overlap_destroy(&overlap); overlap_ready=false; }
        sender.title=@"Overlap check";
    }
    [self refresh];
}
@end
