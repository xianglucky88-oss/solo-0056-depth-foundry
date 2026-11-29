#import "Viewer.h"

static NSButton *Action(NSString *title,Viewer *view,SEL selector,NSInteger tag) {
    NSButton *button=[NSButton buttonWithTitle:title target:view action:selector];
    button.tag=tag;
    return button;
}
NSWindow *BuildWindow(void) {
    NSRect bounds=NSMakeRect(0,0,760,584);
    NSWindow *window=[[NSWindow alloc] initWithContentRect:bounds styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable|NSWindowStyleMaskMiniaturizable backing:NSBackingStoreBuffered defer:NO];
    window.title=@"Depth Foundry";
    Viewer *view=[[Viewer alloc] initWithFrame:NSMakeRect(0,72,760,480)];
    if (!view) return nil;
    [window.contentView addSubview:view];
    NSSegmentedControl *picker=[NSSegmentedControl segmentedControlWithLabels:@[@"Lit",@"Depth",@"Normals"] trackingMode:NSSegmentSwitchTrackingSelectOne target:view action:@selector(changeMode:)];
    picker.selectedSegment=0;
    NSSegmentedControl *axes=[NSSegmentedControl segmentedControlWithLabels:@[@"X",@"Y",@"Z"] trackingMode:NSSegmentSwitchTrackingSelectOne target:view action:@selector(setAxis:)];
    axes.selectedSegment=0;
    NSStackView *tools=[NSStackView stackViewWithViews:@[
        picker,axes,
        Action(@"Attach",view,@selector(reparent:),0),
        Action(@"Detach",view,@selector(detach:),0),
        Action(@"Trial +",view,@selector(trialMove:),1),
        Action(@"Trial -",view,@selector(trialMove:),-1),
        Action(@"Reset camera",view,@selector(resetCamera:),0),
        Action(@"Open OBJ",view,@selector(openMesh:),0),
        Action(@"Save PNG",view,@selector(exportImage:),0),
        Action(@"Save PPM",view,@selector(exportRaw:),0)]];
    tools.spacing=8;
    tools.frame=NSMakeRect(10,554,740,28);
    [window.contentView addSubview:tools];
    NSTextField *hint=[NSTextField labelWithString:@"Keys: x/y/z axis · g/G move · r/R rotate · s/S scale · d detach"];
    hint.frame=NSMakeRect(12,38,730,18);
    [window.contentView addSubview:hint];
    NSTextField *status=[NSTextField labelWithString:@""];
    status.frame=NSMakeRect(12,9,730,20);
    [window.contentView addSubview:status];
    view.status=status;
    [view refresh];
    return window;
}
