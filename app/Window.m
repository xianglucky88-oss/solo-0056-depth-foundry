#import "Viewer.h"

static NSButton *Action(NSString *title,Viewer *view,SEL selector,NSInteger tag) {
    NSButton *button=[NSButton buttonWithTitle:title target:view action:selector];
    button.tag=tag;
    return button;
}

NSWindow *BuildWindow(void) {
    NSRect bounds=NSMakeRect(0,0,760,600);
    NSWindow *window=[[NSWindow alloc] initWithContentRect:bounds styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable|NSWindowStyleMaskMiniaturizable backing:NSBackingStoreBuffered defer:NO];
    window.title=@"Depth Foundry";
    Viewer *view=[[Viewer alloc] initWithFrame:NSMakeRect(0,76,760,480)];
    if (!view) return nil;
    [window.contentView addSubview:view];
    NSSegmentedControl *picker=[NSSegmentedControl segmentedControlWithLabels:@[@"Lit",@"Depth",@"Normals"] trackingMode:NSSegmentSwitchTrackingSelectOne target:view action:@selector(changeMode:)];
    picker.selectedSegment=0;
    NSStackView *tools=[NSStackView stackViewWithViews:@[picker,Action(@"Reset camera",view,@selector(resetCamera:),0),Action(@"Open OBJ",view,@selector(openMesh:),0),Action(@"Save PNG",view,@selector(exportImage:),0),Action(@"Save PPM",view,@selector(exportRaw:),0)]];
    tools.spacing=8;
    tools.frame=NSMakeRect(10,568,740,28);
    [window.contentView addSubview:tools];
    NSButton *shadow=[NSButton buttonWithTitle:@"投影检查" target:view action:@selector(toggleShadows:)];
    [shadow setButtonType:NSButtonTypeSwitch];
    shadow.state=NSControlStateValueOff;
    NSStackView *lights=[NSStackView stackViewWithViews:@[
        shadow,
        Action(@"光向左转",view,@selector(rotateLight:),0),
        Action(@"光向右转",view,@selector(rotateLight:),1),
        Action(@"光向下",view,@selector(rotateLight:),2),
        Action(@"光向上",view,@selector(rotateLight:),3)
    ]];
    lights.spacing=8;
    lights.frame=NSMakeRect(10,532,740,28);
    [window.contentView addSubview:lights];
    NSTextField *status=[NSTextField labelWithString:@""];
    status.frame=NSMakeRect(12,9,730,20);
    [window.contentView addSubview:status];
    view.status=status;
    [view refresh];
    return window;
}
