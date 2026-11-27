#import "Viewer.h"

void InstallMenu(void) {
    NSMenu *menu=[[NSMenu alloc] init];
    NSMenuItem *app=[[NSMenuItem alloc] init];
    app.submenu=[[NSMenu alloc] initWithTitle:@"Depth Foundry"];
    [app.submenu addItemWithTitle:@"Quit Depth Foundry" action:@selector(terminate:) keyEquivalent:@"q"];
    [menu addItem:app];
    NSApp.mainMenu=menu;
}
