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
    NSTextField *label=[NSTextField labelWithString:@"Selected object opacity"];
    NSSlider *slider=[NSSlider sliderWithTarget:view action:@selector(changeOpacity:)];
    slider.minValue=0; slider.maxValue=100; slider.integerValue=100; slider.enabled=NO;
    [slider setFrame:NSMakeRect(0,0,120,22)];
    NSStackView *tools=[NSStackView stackViewWithViews:@[picker,Action(@"Reset camera",view,@selector(resetCamera:)),Action(@"Open OBJ",view,@selector(openMesh:)),Action(@"Save PNG",view,@selector(exportImage:)),Action(@"Save PPM",view,@selector(exportRaw:)),label,slider]];
    tools.spacing=8;
    tools.frame=NSMakeRect(10,518,740,28);
    [window.contentView addSubview:tools];
    NSTextField *status=[NSTextField labelWithString:@""];
    status.frame=NSMakeRect(12,9,730,20);
    [window.contentView addSubview:status];
    view.status=status;
    view.opacity_slider=slider;
    [view refresh];
    return window;
}
