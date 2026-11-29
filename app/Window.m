#import "Viewer.h"

static NSButton *Action(NSString *title,Viewer *view,SEL selector) {
    return [NSButton buttonWithTitle:title target:view action:selector];
}
NSWindow *BuildWindow(void) {
    NSRect bounds=NSMakeRect(0,0,1040,548);
    NSWindow *window=[[NSWindow alloc] initWithContentRect:bounds styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable|NSWindowStyleMaskMiniaturizable backing:NSBackingStoreBuffered defer:NO];
    window.title=@"Depth Foundry";
    Viewer *view=[[Viewer alloc] initWithFrame:NSMakeRect(0,36,760,480)];
    if (!view) return nil;
    [window.contentView addSubview:view];
    NSSegmentedControl *picker=[NSSegmentedControl segmentedControlWithLabels:@[@"Lit",@"Depth",@"Normals",@"Paint"] trackingMode:NSSegmentSwitchTrackingSelectOne target:view action:@selector(changeMode:)];
    picker.selectedSegment=0;
    NSPopUpButton *materials=[[NSPopUpButton alloc] initWithFrame:NSMakeRect(0,0,150,26) pullsDown:NO];
    materials.target=view;
    materials.action=@selector(changeMaterial:);
    NSTextField *materialLabel=[NSTextField labelWithString:@"Material"];
    NSColorWell *colorWell=[[NSColorWell alloc] initWithFrame:NSMakeRect(0,0,48,26)];
    colorWell.target=view;
    colorWell.action=@selector(changeColor:);
    colorWell.color=[NSColor colorWithSRGBRed:214/255.0 green:69/255.0 blue:96/255.0 alpha:1];
    NSStackView *tools=[NSStackView stackViewWithViews:@[picker,materialLabel,materials,colorWell,Action(@"Reset camera",view,@selector(resetCamera:)),Action(@"Open OBJ",view,@selector(openMesh:)),Action(@"Save PNG",view,@selector(exportImage:)),Action(@"Save PPM",view,@selector(exportRaw:))]];
    tools.spacing=8;
    tools.frame=NSMakeRect(10,518,1020,28);
    [window.contentView addSubview:tools];
    NSTextField *status=[NSTextField labelWithString:@""];
    status.frame=NSMakeRect(12,9,1010,20);
    [window.contentView addSubview:status];
    view.status=status;
    view.materialPopup=materials;
    view.colorWell=colorWell;
    [view syncMaterialPopup];
    [view refresh];
    return window;
}
