#import "Viewer.h"

static NSButton *Action(NSString *title,Viewer *view,SEL selector) {
    return [NSButton buttonWithTitle:title target:view action:selector];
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
    NSStackView *tools=[NSStackView stackViewWithViews:@[picker,Action(@"Reset camera",view,@selector(resetCamera:)),Action(@"Open OBJ",view,@selector(openMesh:)),Action(@"Save PNG",view,@selector(exportImage:)),Action(@"Save PPM",view,@selector(exportRaw:)),Action(@"Save Plate",view,@selector(savePlate:)),Action(@"Open Plate",view,@selector(openPlate:)),Action(@"Plate Only",view,@selector(toggleSolo:)),Action(@"Close Plate",view,@selector(closePlate:))]];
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
