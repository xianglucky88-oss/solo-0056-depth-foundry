#import "Viewer.h"

static NSButton *Action(NSString *title,Viewer *view,SEL selector) {
    return [NSButton buttonWithTitle:title target:view action:selector];
}

static NSButton *Toggle(NSString *title,Viewer *view,SEL selector) {
    NSButton *button=[NSButton buttonWithTitle:title target:view action:selector];
    button.buttonType=NSButtonTypeToggle;
    return button;
}

NSWindow *BuildWindow(void) {
    NSRect bounds=NSMakeRect(0,0,760,548);
    NSWindow *window=[[NSWindow alloc] initWithContentRect:bounds styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable|NSWindowStyleMaskMiniaturizable backing:NSBackingStoreBuffered defer:NO];
    window.title=@"Depth Foundry";
    Viewer *view=[[Viewer alloc] initWithFrame:NSMakeRect(0,36,760,480)];
    if (!view) return nil;
    [window.contentView addSubview:view];
    NSSegmentedControl *picker=[NSSegmentedControl segmentedControlWithLabels:@[@"Lit",@"Depth",@"Normals"] trackingMode:NSSegmentSwitchTrackingSelectOne target:view action:@selector(changeMode:)];
    picker.selectedSegment=0;
    NSButton *measure=Toggle(@"Measure",view,@selector(toggleMeasure:));
    view.measureButton=measure;
    NSStackView *tools=[NSStackView stackViewWithViews:@[picker,measure,Action(@"Clear",view,@selector(clearMeasure:)),Action(@"Reset camera",view,@selector(resetCamera:)),Action(@"Open OBJ",view,@selector(openMesh:)),Action(@"Save PNG",view,@selector(exportImage:)),Action(@"Save PPM",view,@selector(exportRaw:))]];
    tools.spacing=8;
    tools.frame=NSMakeRect(10,518,740,28);
    [window.contentView addSubview:tools];
    NSTextField *status=[NSTextField labelWithString:@""];
    status.frame=NSMakeRect(12,9,730,20);
    [window.contentView addSubview:status];
    view.status=status;
    [view refresh];
    return window;
}
