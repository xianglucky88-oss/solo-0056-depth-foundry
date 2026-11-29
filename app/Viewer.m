#import "Viewer.h"

@implementation Viewer
- (instancetype)initWithFrame:(NSRect)bounds {
    if (!(self=[super initWithFrame:bounds])) return nil;
    if (!frame_init(&frame, 760, 480) || !sample_scene(&scene)) return nil;
    paintColor=(Color){214,69,96};
    [self resetCamera:nil];
    return self;
}
- (void)dealloc { frame_destroy(&frame); scene_destroy(&scene); }
- (BOOL)isFlipped { return YES; }
- (void)drawRect:(NSRect)dirty {
    [super drawRect:dirty];
    [FrameImage(&frame) drawInRect:self.bounds fromRect:NSZeroRect operation:NSCompositingOperationSourceOver fraction:1 respectFlipped:YES hints:nil];
}
- (Camera)currentCamera { return orbit(yaw,pitch,radius,1.6f); }
- (BOOL)paintActive { return mode==PAINT && selection!=0; }

- (int)screenX:(NSPoint)point {
    return (int)floor(point.x*frame.width/self.bounds.size.width);
}
- (int)screenY:(NSPoint)point {
    return (int)floor(point.y*frame.height/self.bounds.size.height);
}

- (void)refresh {
    if ([self paintActive]) {
        render_paint(&frame,&scene,[self currentCamera],selection,paintMaterial);
        const Object *object=&scene.objects[selection-1];
        self.status.stringValue=[NSString stringWithFormat:@"Painting · %s · material %s · drag to brush, other surfaces keep their culling",object->name,object->materials.names[paintMaterial]];
    } else {
        render(&frame,&scene,[self currentCamera],mode,selection);
        self.status.stringValue = selection ? [NSString stringWithFormat:@"Selected · %s",scene.objects[selection-1].name] : @"Drag to orbit · Scroll to zoom · Click a surface to select";
    }
    self.needsDisplay = YES;
}

- (void)syncMaterialPopup {
    NSPopUpButton *popup=self.materialPopup;
    if (!popup) return;
    [popup removeAllItems];
    if (selection && selection<=scene.count) {
        const Materials *materials=&scene.objects[selection-1].materials;
        for (size_t i=0;i<materials->name_count;i++) {
            [popup addItemWithTitle:[NSString stringWithUTF8String:materials->names[i]]];
        }
        if (paintMaterial>=materials->name_count) paintMaterial=0;
        [popup selectItemAtIndex:(NSInteger)paintMaterial];
        popup.enabled=YES;
        self.colorWell.enabled=YES;
    } else {
        [popup addItemWithTitle:@"No object selected"];
        popup.enabled=NO;
        self.colorWell.enabled=NO;
    }
}

- (void)changeMode:(NSSegmentedControl *)sender {
    mode=(Mode)sender.selectedSegment;
    if (mode==PAINT) {
        if (!selection) {
            /* Paint needs a target object; fall back to Lit until one is selected. */
            mode=BEAUTY;
            sender.selectedSegment=0;
            Alert(self.window,@"Select an object first, then choose a material to paint both of its sides.");
        } else {
            paintMaterial=0;
        }
    }
    [self syncMaterialPopup];
    [self refresh];
}

- (void)changeMaterial:(NSPopUpButton *)sender {
    if ([self paintActive]) {
        paintMaterial=(size_t)sender.indexOfSelectedItem;
        [self refresh];
    }
}

- (void)changeColor:(NSColorWell *)sender {
    NSColor *rgb=[sender.color colorUsingColorSpace:NSColorSpace.sRGBColorSpace];
    paintColor=(Color){
        (uint8_t)round(rgb.redComponent*255),
        (uint8_t)round(rgb.greenComponent*255),
        (uint8_t)round(rgb.blueComponent*255)
    };
}

- (void)resetCamera:(id)sender {
    (void)sender;
    yaw=.37f; pitch=.33f; radius=5.8f; selection=0;
    stroking=false;
    [self syncMaterialPopup];
    [self refresh];
}

/* A stroke keeps the framing captured at mouse-down for its whole duration. */
- (void)beginStrokeAt:(NSPoint)point {
    if (![self paintActive]) return;
    strokeCamera=[self currentCamera];
    render_paint(&frame,&scene,strokeCamera,selection,paintMaterial);
    stroking=true;
    lastX=[self screenX:point];
    lastY=[self screenY:point];
    paint_stroke(&frame,&scene,selection,paintMaterial,paintColor,lastX,lastY,lastX,lastY);
    render_paint(&frame,&scene,strokeCamera,selection,paintMaterial);
    self.needsDisplay=YES;
}

- (void)extendStrokeTo:(NSPoint)point {
    if (!stroking) return;
    int x=[self screenX:point], y=[self screenY:point];
    /* Hit testing uses the unchanged stroke frame; thin faces between samples are swept. */
    paint_stroke(&frame,&scene,selection,paintMaterial,paintColor,lastX,lastY,x,y);
    lastX=x; lastY=y;
    render_paint(&frame,&scene,strokeCamera,selection,paintMaterial);
    self.needsDisplay=YES;
}

- (void)endStroke { stroking=false; }
@end
