#import "Viewer.h"

static NSButton *Action(NSString *title,Viewer *view,SEL selector) {
    return [NSButton buttonWithTitle:title target:view action:selector];
}

static NSSlider *Slider(Viewer *view,SEL action,float value,CGFloat width) {
    NSSlider *slider=[NSSlider sliderWithTarget:view action:action];
    slider.minValue=0; slider.maxValue=1; slider.doubleValue=value;
    slider.frame=NSMakeRect(0,0,width,20);
    return slider;
}

static NSTextField *Label(NSString *text) {
    NSTextField *label=[NSTextField labelWithString:text];
    [label sizeToFit];
    return label;
}

NSWindow *BuildWindow(void) {
    NSRect bounds=NSMakeRect(0,0,760,584);
    NSWindow *window=[[NSWindow alloc] initWithContentRect:bounds styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable|NSWindowStyleMaskMiniaturizable backing:NSBackingStoreBuffered defer:NO];
    window.title=@"Depth Foundry";
    Viewer *view=[[Viewer alloc] initWithFrame:NSMakeRect(0,36,760,480)];
    if (!view) return nil;
    [window.contentView addSubview:view];

    NSSegmentedControl *picker=[NSSegmentedControl segmentedControlWithLabels:@[@"Lit",@"Depth",@"Normals"] trackingMode:NSSegmentSwitchTrackingSelectOne target:view action:@selector(changeMode:)];
    picker.selectedSegment=0;
    NSStackView *tools=[NSStackView stackViewWithViews:@[picker,Action(@"Reset camera",view,@selector(resetCamera:)),Action(@"Open OBJ",view,@selector(openMesh:)),Action(@"Save PNG",view,@selector(exportImage:)),Action(@"Save PPM",view,@selector(exportRaw:))]];
    tools.spacing=8;
    tools.frame=NSMakeRect(10,552,740,28);
    [window.contentView addSubview:tools];

    /* 剖切工具行：开关、切除侧、位置、朝向（偏航/俯仰） */
    NSButton *sectionToggle=[NSButton checkboxWithTitle:@"Section" target:view action:@selector(toggleSection:)];
    NSButton *flip=Action(@"Flip cut side",view,@selector(flipSection:));
    NSTextField *posLabel=Label(@"Position");
    NSSlider *position=Slider(view,@selector(movePlane:),0.5f,110);
    NSTextField *yawLabel=Label(@"Yaw");
    NSSlider *yaw=Slider(view,@selector(tiltPlane:),0.5f,90);
    NSTextField *pitchLabel=Label(@"Pitch");
    NSSlider *pitch=Slider(view,@selector(turnPlane:),1.0f,90);
    NSStackView *sectionTools=[NSStackView stackViewWithViews:@[sectionToggle,flip,posLabel,position,yawLabel,yaw,pitchLabel,pitch]];
    sectionTools.spacing=8;
    sectionTools.frame=NSMakeRect(10,518,740,26);
    [window.contentView addSubview:sectionTools];

    NSTextField *status=[NSTextField labelWithString:@""];
    status.frame=NSMakeRect(12,9,730,20);
    [window.contentView addSubview:status];
    view.status=status;
    [view refresh];
    return window;
}
