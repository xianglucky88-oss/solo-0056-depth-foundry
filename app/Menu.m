#import "Viewer.h"

static NSMenuItem *Item(NSString *title,SEL action,NSString *key) {
    NSMenuItem *item=[[NSMenuItem alloc] initWithTitle:title action:action keyEquivalent:key];
    item.target=nil; /* resolved through the responder chain, enabling validation */
    return item;
}

void InstallMenu(void) {
    NSMenu *menu=[[NSMenu alloc] init];
    NSMenuItem *app=[[NSMenuItem alloc] init];
    app.submenu=[[NSMenu alloc] initWithTitle:@"Depth Foundry"];
    [app.submenu addItemWithTitle:@"Quit Depth Foundry" action:@selector(terminate:) keyEquivalent:@"q"];
    [menu addItem:app];

    NSMenuItem *plate=[[NSMenuItem alloc] init];
    plate.submenu=[[NSMenu alloc] initWithTitle:@"Plate"];
    [plate.submenu addItem:Item(@"Save Plate…",@selector(savePlate:),@"s")];
    [plate.submenu addItem:Item(@"Open Plate…",@selector(openPlate:),@"o")];
    [plate.submenu addItem:Item(@"View Plate Only",@selector(toggleSolo:),@"1")];
    [plate.submenu addItem:Item(@"Close Plate",@selector(closePlate:),@"0")];
    [menu addItem:plate];

    NSApp.mainMenu=menu;
}
