#import "Viewer.h"

@implementation Viewer
- (instancetype)initWithFrame:(NSRect)bounds {
    if (!(self=[super initWithFrame:bounds])) return nil;
    if (!frame_init(&frame, 760, 480) || !sample_scene(&scene)) return nil;
    hasPlate=NO; solo=NO;
    plate=(Plate){0};
    soloFrame=(Frame){0};
    [self resetCamera:nil];
    return self;
}
- (void)dealloc {
    frame_destroy(&frame);
    frame_destroy(&soloFrame);
    if (hasPlate) plate_destroy(&plate);
    scene_destroy(&scene);
}
- (BOOL)isFlipped { return YES; }
- (void)drawRect:(NSRect)dirty {
    [super drawRect:dirty];
    if (solo && hasPlate) {
        /* Standalone view: fixed capture framing, native pixel size, centered. */
        NSImage *image=SoloImage(&soloFrame);
        NSSize size=image.size;
        NSRect target=NSMakeRect((self.bounds.size.width-size.width)*.5f,
                                 (self.bounds.size.height-size.height)*.5f,
                                 size.width,size.height);
        [image drawInRect:target fromRect:NSZeroRect operation:NSCompositingOperationSourceOver
                 fraction:1 respectFlipped:YES hints:nil];
        return;
    }
    [FrameImage(&frame) drawInRect:self.bounds fromRect:NSZeroRect operation:NSCompositingOperationSourceOver fraction:1 respectFlipped:YES hints:nil];
}
- (void)refresh {
    Camera camera=orbit(yaw,pitch,radius,1.6f);
    if (solo && hasPlate) {
        if (soloFrame.width!=plate.width || soloFrame.height!=plate.height) {
            frame_destroy(&soloFrame);
            frame_init(&soloFrame,plate.width,plate.height);
        }
        frame_clear(&soloFrame);
        plate_composite(&soloFrame,&plate,plate.camera,PLATE_OWNER_SOLO);
        self.status.stringValue=[NSString stringWithFormat:@"Plate only · %d×%d capture · empty pixels transparent",plate.width,plate.height];
        self.needsDisplay=YES;
        return;
    }
    render(&frame,&scene,camera,mode,selection);
    if (hasPlate) plate_composite(&frame,&plate,camera,PLATE_OWNER_CLEAR);
    if (hasPlate) {
        self.status.stringValue=[NSString stringWithFormat:@"Reference plate composited · %d×%d · click on the plate clears selection",plate.width,plate.height];
    } else {
        self.status.stringValue = selection ? [NSString stringWithFormat:@"Selected · %s",scene.objects[selection-1].name] : @"Drag to orbit · Scroll to zoom · Click a surface to select";
    }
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
- (BOOL)validateMenuItem:(NSMenuItem *)item {
    SEL action=item.action;
    if (action==@selector(closePlate:) || action==@selector(toggleSolo:)) {
        BOOL ready=hasPlate;
        if (action==@selector(toggleSolo:))
            item.title=solo ? @"Back to Composite" : @"View Plate Only";
        return ready;
    }
    return YES;
}
@end
