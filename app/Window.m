#import "Viewer.h"

static NSButton *Action(NSString *title,Viewer *view,SEL selector) {
    return [NSButton buttonWithTitle:title target:view action:selector];
}
NSWindow *BuildWindow(void) {
    NSRect bounds=NSMakeRect(0,0,980,548);
    NSWindow *window=[[NSWindow alloc] initWithContentRect:bounds styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable|NSWindowStyleMaskMiniaturizable backing:NSBackingStoreBuffered defer:NO];
    window.title=@"Depth Foundry";
    Viewer *view=[[Viewer alloc] initWithFrame:NSMakeRect(0,36,980,480)];
    if (!view) return nil;
    [window.contentView addSubview:view];
    NSSegmentedControl *picker=[NSSegmentedControl segmentedControlWithLabels:@[@"Lit",@"Depth",@"Normals"] trackingMode:NSSegmentSwitchTrackingSelectOne target:view action:@selector(changeMode:)];
    picker.selectedSegment=0;
    NSButton *inspector=[NSButton checkboxWithTitle:@"Edge inspect" target:view action:@selector(toggleInspect:)];
    inspector.state=NSControlStateValueOff;
    NSSlider *crease=[[NSSlider alloc] initWithFrame:NSMakeRect(0,0,120,22)];
    [crease setTarget:view];
    [crease setAction:@selector(changeCrease:)];
    crease.minValue=1; crease.maxValue=120; crease.floatValue=30;
    crease.toolTip=@"Crease angle threshold (degrees)";
    NSTextField *angle=[NSTextField labelWithString:@"Crease 30°"];
    angle.tag=77;
    NSStackView *tools=[NSStackView stackViewWithViews:@[picker,inspector,crease,angle,Action(@"Reset camera",view,@selector(resetCamera:)),Action(@"Open OBJ",view,@selector(openMesh:)),Action(@"Save PNG",view,@selector(exportImage:)),Action(@"Save PPM",view,@selector(exportRaw:))]];
    tools.spacing=8;
    tools.frame=NSMakeRect(10,518,960,28);
    [window.contentView addSubview:tools];
    NSTextField *status=[NSTextField labelWithString:@""];
    status.frame=NSMakeRect(12,9,950,20);
    [window.contentView addSubview:status];
    view.status=status;
    [view refresh];
    return window;
}
