#import "Viewer.h"

#define TURNTABLE_ZOOM 1.6f
#define TURNTABLE_TAU 6.283185307179586f
#define TURNTABLE_MIN_FRAMES 2
#define TURNTABLE_MAX_FRAMES 360
#define TURNTABLE_PLAY_SECONDS .09f

/* A proof is a frozen snapshot: geometry pointer, orientation and mode come
   from the moment it opens, and every frame is encoded once. Main-view changes
   afterwards cannot alter this batch. */
@interface TurntableProof : NSWindow <NSWindowDelegate>
@end

@implementation TurntableProof {
    const Object *_object;
    Vec _center;
    Mode _mode;
    float _startYaw, _pitch, _radius;
    int _width, _height, _frameCount, _index;
    NSMutableArray<NSData *> *_png;
    NSImageView *_image;
    NSSlider *_slider;
    NSTextField *_caption;
    NSButton *_playButton, *_exportButton;
    NSTimer *_timer;
    BOOL _playing, _exporting;
    volatile int _cancel;
    NSWindow *_progress;
    NSProgressIndicator *_bar;
    NSTextField *_progressLabel;
}

static NSMutableArray<TurntableProof *> *ActiveProofs(void) {
    static NSMutableArray *proofs;
    static dispatch_once_t once;
    dispatch_once(&once, ^{ proofs=[NSMutableArray array]; });
    return proofs;
}

- (instancetype)initWithObject:(const Object *)object
                           yaw:(float)yaw pitch:(float)pitch
                          mode:(Mode)mode
                         width:(int)width height:(int)height
                    frameCount:(int)frameCount {
    NSRect bounds=NSMakeRect(0,0,(CGFloat)width+40,(CGFloat)height+150);
    if (!(self=[super initWithContentRect:bounds styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable backing:NSBackingStoreBuffered defer:NO])) return nil;
    _object=object; _startYaw=yaw; _pitch=pitch; _mode=mode;
    _width=width; _height=height; _frameCount=frameCount; _index=0;
    Vec low,high;
    object_bounds(object,&low,&high);
    _center=scale(add(low,high),.5f);
    /* Five percent beyond the shortest radius that satisfies every constraint. */
    _radius=turntable_min_radius(object,width,height,TURNTABLE_ZOOM,.2f,pitch)*1.05f;

    Frame frame;
    if (!frame_init(&frame,width,height)) return nil;
    _png=[NSMutableArray arrayWithCapacity:frameCount];
    for (int i=0;i<frameCount;i++) {
        float angle=_startYaw+TURNTABLE_TAU*i/frameCount;
        Camera camera=turntable_camera(_center,angle,_pitch,_radius,TURNTABLE_ZOOM);
        render_turntable(&frame,object,camera,mode);
        NSBitmapImageRep *bitmap=[[NSBitmapImageRep alloc] initWithBitmapDataPlanes:NULL pixelsWide:width pixelsHigh:height bitsPerSample:8 samplesPerPixel:3 hasAlpha:NO isPlanar:NO colorSpaceName:NSDeviceRGBColorSpace bytesPerRow:width*3 bitsPerPixel:24];
        memcpy(bitmap.bitmapData,frame.rgb,(size_t)width*height*3);
        NSData *data=[bitmap representationUsingType:NSBitmapImageFileTypePNG properties:@{}];
        if (!data) { frame_destroy(&frame); return nil; }
        [_png addObject:data];
    }
    frame_destroy(&frame);

    self.title=[NSString stringWithFormat:@"Turntable proof · %s",object->name];
    self.delegate=self;
    NSView *content=self.contentView;
    _image=[[NSImageView alloc] initWithFrame:NSMakeRect(20,70,width,height)];
    _image.imageScaling=NSImageScaleAxesIndependently;
    [content addSubview:_image];
    _slider=[[NSSlider alloc] initWithFrame:NSMakeRect(20,38,width,24)];
    _slider.minValue=1; _slider.maxValue=frameCount; _slider.integerValue=1;
    _slider.target=self; _slider.action=@selector(chooseFrame:);
    _slider.continuous=YES;
    [content addSubview:_slider];
    _playButton=[NSButton buttonWithTitle:@"Play loop" target:self action:@selector(togglePlay:)];
    _playButton.frame=NSMakeRect(20,8,110,28);
    [content addSubview:_playButton];
    NSButton *prev=[NSButton buttonWithTitle:@"◀" target:self action:@selector(prevFrame:)];
    prev.frame=NSMakeRect(138,8,40,28);
    [content addSubview:prev];
    NSButton *next=[NSButton buttonWithTitle:@"▶" target:self action:@selector(nextFrame:)];
    next.frame=NSMakeRect(184,8,40,28);
    [content addSubview:next];
    _exportButton=[NSButton buttonWithTitle:@"Export PNG set…" target:self action:@selector(exportSet:)];
    _exportButton.frame=NSMakeRect(width-150,8,170,28);
    [content addSubview:_exportButton];
    _caption=[NSTextField labelWithString:@""];
    _caption.frame=NSMakeRect(240,12,width-400,20);
    [content addSubview:_caption];
    [self showFrame];
    [ActiveProofs() addObject:self];
    return self;
}

- (void)windowWillClose:(NSNotification *)notification {
    (void)notification;
    [_timer invalidate];
    [ActiveProofs() removeObject:self];
}

- (void)showFrame {
    NSBitmapImageRep *bitmap=[NSBitmapImageRep imageRepWithData:_png[_index]];
    NSImage *image=[[NSImage alloc] initWithSize:NSMakeSize(_width,_height)];
    [image addRepresentation:bitmap];
    _image.image=image;
    _slider.integerValue=_index+1;
    _caption.stringValue=[NSString stringWithFormat:@"Frame %d / %d",_index+1,_frameCount];
}

- (void)chooseFrame:(NSSlider *)sender { _index=(int)sender.integerValue-1; [self showFrame]; }
- (void)nextFrame:(id)sender { (void)sender; _index=(_index+1)%_frameCount; [self showFrame]; }
- (void)prevFrame:(id)sender { (void)sender; _index=(_index+_frameCount-1)%_frameCount; [self showFrame]; }

- (void)togglePlay:(id)sender {
    (void)sender;
    _playing=!_playing;
    _playButton.title=_playing ? @"Stop" : @"Play loop";
    if (_playing) _timer=[NSTimer scheduledTimerWithTimeInterval:TURNTABLE_PLAY_SECONDS target:self selector:@selector(advance:) userInfo:nil repeats:YES];
    else { [_timer invalidate]; _timer=nil; }
}

- (void)advance:(NSTimer *)timer {
    (void)timer;
    _index=(_index+1)%_frameCount;
    [self showFrame];
}

- (int)digitsForCount {
    int digits=1, value=_frameCount;
    while (value>=10) { value/=10; digits++; }
    return digits;
}

- (void)exportSet:(id)sender {
    (void)sender;
    NSOpenPanel *panel=[NSOpenPanel openPanel];
    panel.title=@"Choose a destination for the PNG set";
    panel.message=@"A new delivery directory is created here only once every frame is written.";
    panel.canChooseDirectories=YES;
    panel.canChooseFiles=NO;
    panel.canCreateDirectories=YES;
    panel.prompt=@"Export";
    [panel beginSheetModalForWindow:self completionHandler:^(NSModalResponse response) {
        if (response==NSModalResponseOK) [self beginExportAt:panel.URL];
    }];
}

- (void)beginExportAt:(NSURL *)directory {
    _exporting=YES; _cancel=0;
    _exportButton.enabled=NO;
    NSString *staging=[NSString stringWithFormat:@".turntable-staging-%@",[[NSUUID UUID] UUIDString]];
    NSURL *stagingURL=[directory URLByAppendingPathComponent:staging];
    NSFileManager *manager=[[NSFileManager alloc] init];
    NSError *error=nil;
    if (![manager createDirectoryAtURL:stagingURL withIntermediateDirectories:YES attributes:nil error:&error]) {
        [self finishExportWithSuccess:NO message:@"Could not create the delivery directory."];
        return;
    }

    NSRect sheet=NSMakeRect(0,0,380,140);
    _progress=[[NSWindow alloc] initWithContentRect:sheet styleMask:NSWindowStyleMaskTitled backing:NSBackingStoreBuffered defer:NO];
    _progress.title=@"Exporting turntable";
    _bar=[[NSProgressIndicator alloc] initWithFrame:NSMakeRect(20,70,340,24)];
    _bar.indeterminate=NO; _bar.minValue=0; _bar.maxValue=_frameCount;
    [_progress.contentView addSubview:_bar];
    _progressLabel=[NSTextField labelWithString:[NSString stringWithFormat:@"0 / %d frames",_frameCount]];
    _progressLabel.frame=NSMakeRect(20,40,340,20);
    [_progress.contentView addSubview:_progressLabel];
    NSButton *cancel=[NSButton buttonWithTitle:@"Cancel" target:self action:@selector(cancelExport:)];
    cancel.frame=NSMakeRect(140,8,100,28);
    [_progress.contentView addSubview:cancel];
    [self beginSheet:_progress completionHandler:nil];

    int width=_width,height=_height,frameCount=_frameCount,digits=[self digitsForCount];
    NSArray<NSData *> *snapshot=[_png copy];
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED,0),^{
        BOOL success=YES;
        for (int i=0;i<frameCount;i++) {
            if (_cancel) { success=NO; break; }
            NSData *data=snapshot[i];
            NSBitmapImageRep *check=[NSBitmapImageRep imageRepWithData:data];
            if (!check || check.pixelsWide!=width || check.pixelsHigh!=height) { success=NO; break; }
            NSString *name=[NSString stringWithFormat:@"frame_%0*d.png",digits,i+1];
            NSURL *file=[stagingURL URLByAppendingPathComponent:name];
            if (![data writeToURL:file options:NSDataWritingAtomic error:&error]) { success=NO; break; }
            /* Re-read the delivered bytes so a finished file matches the proof exactly. */
            if (![[NSData dataWithContentsOfURL:file] isEqualToData:data]) { success=NO; break; }
            int done=i+1;
            dispatch_async(dispatch_get_main_queue(),^{
                _bar.doubleValue=done;
                _progressLabel.stringValue=[NSString stringWithFormat:@"%d / %d frames",done,frameCount];
            });
        }
        NSURL *delivered=nil;
        if (success) {
            delivered=[self uniqueDirectoryIn:directory manager:manager error:&error];
            if (delivered) success=[manager moveItemAtURL:stagingURL toURL:delivered error:&error];
        }
        if (!success) [manager removeItemAtURL:stagingURL error:NULL];
        dispatch_async(dispatch_get_main_queue(),^{
            [self endSheet:_progress];
            _progress=nil;
            if (success) [self finishExportWithSuccess:YES message:[NSString stringWithFormat:@"Delivered %d frames to %@",frameCount,delivered.path]];
            else [self finishExportWithSuccess:NO message:_cancel ? @"Export cancelled; previous deliveries were kept." : @"Export failed; previous deliveries were kept."];
        });
    });
}

- (NSURL *)uniqueDirectoryIn:(NSURL *)directory manager:(NSFileManager *)manager error:(NSError **)error {
    NSString *base=[NSString stringWithFormat:@"turntable_%s",_object->name];
    NSCharacterSet *illegal=[NSCharacterSet characterSetWithCharactersInString:@"/\\:?%*|\"<>"];
    base=[[base componentsSeparatedByCharactersInSet:illegal] componentsJoinedByString:@"_"];
    for (int attempt=1;attempt<10000;attempt++) {
        NSString *name=attempt==1 ? base : [NSString stringWithFormat:@"%@-%d",base,attempt];
        NSURL *candidate=[directory URLByAppendingPathComponent:name];
        if (![manager fileExistsAtPath:candidate.path]) {
            if ([manager createDirectoryAtURL:candidate withIntermediateDirectories:NO attributes:nil error:error]) return candidate;
            return nil;
        }
    }
    return nil;
}

- (void)cancelExport:(id)sender { (void)sender; _cancel=1; }

- (void)finishExportWithSuccess:(BOOL)success message:(NSString *)message {
    _exporting=NO;
    _exportButton.enabled=YES;
    NSAlert *alert=[[NSAlert alloc] init];
    alert.messageText=message;
    alert.alertStyle=success ? NSAlertStyleInformational : NSAlertStyleWarning;
    [alert beginSheetModalForWindow:self completionHandler:nil];
}

@end

@implementation Viewer (Turntable)

- (void)startTurntable:(id)sender {
    (void)sender;
    if (!selection) {
        Alert(self.window,@"Select a part first, then open its turntable proof.");
        return;
    }
    const Object *object=&scene.objects[selection-1];
    NSAlert *dialog=[[NSAlert alloc] init];
    dialog.messageText=[NSString stringWithFormat:@"Turntable proof · %s",object->name];
    dialog.informativeText=[NSString stringWithFormat:@"Frames stay within %d × %d px. Each edge keeps one tenth clear and the camera distance is fixed.",frame.width,frame.height];
    [dialog addButtonWithTitle:@"Create proof"];
    [dialog addButtonWithTitle:@"Cancel"];
    NSTextField *widthField=[NSTextField textFieldWithString:[NSString stringWithFormat:@"%d",frame.width]];
    NSTextField *heightField=[NSTextField textFieldWithString:[NSString stringWithFormat:@"%d",frame.height]];
    NSTextField *countField=[NSTextField textFieldWithString:@"24"];
    widthField.frame=NSMakeRect(0,0,90,24); heightField.frame=NSMakeRect(0,0,90,24); countField.frame=NSMakeRect(0,0,90,24);
    NSGridView *grid=[NSGridView gridViewWithViews:@[
        @[[NSTextField labelWithString:@"Output width"],widthField],
        @[[NSTextField labelWithString:@"Output height"],heightField],
        @[[NSTextField labelWithString:@"Frames per turn"],countField]
    ]];
    grid.rowSpacing=8; grid.columnSpacing=12;
    dialog.accessoryView=grid;
    [dialog.window makeFirstResponder:countField];
    if ([dialog runModal]!=NSAlertFirstButtonReturn) return;

    NSInteger width=widthField.integerValue, height=heightField.integerValue, count=countField.integerValue;
    if (width<1 || width>4096 || height<1 || height>4096) {
        Alert(self.window,@"Width and height must stay between 1 and 4096 pixels.");
        return;
    }
    if (count<TURNTABLE_MIN_FRAMES || count>TURNTABLE_MAX_FRAMES) {
        Alert(self.window,[NSString stringWithFormat:@"Frames per turn must be between %d and %d.",TURNTABLE_MIN_FRAMES,TURNTABLE_MAX_FRAMES]);
        return;
    }
    TurntableProof *proof=[[TurntableProof alloc] initWithObject:object yaw:yaw pitch:pitch mode:mode width:(int)width height:(int)height frameCount:(int)count];
    if (!proof) {
        Alert(self.window,@"Could not build the turntable proof.");
        return;
    }
    [proof center];
    [proof makeKeyAndOrderFront:nil];
}

@end
