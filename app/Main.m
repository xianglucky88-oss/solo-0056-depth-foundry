#import "Viewer.h"

@interface FoundryApp : NSObject <NSApplicationDelegate>
@property (strong) NSWindow *window;
@end
@implementation FoundryApp
- (void)applicationDidFinishLaunching:(NSNotification *)notification {
    (void)notification;
    InstallMenu();
    self.window=BuildWindow();
    if (!self.window) { [NSApp terminate:nil]; return; }
    [self.window center];
    [self.window makeKeyAndOrderFront:nil];
    [NSApp activateIgnoringOtherApps:YES];
}
- (BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication *)sender {
    (void)sender;
    return YES;
}
@end

int main(void) {
    @autoreleasepool {
        NSApplication *app=NSApplication.sharedApplication;
        [app setActivationPolicy:NSApplicationActivationPolicyRegular];
        FoundryApp *delegate=[[FoundryApp alloc] init];
        app.delegate=delegate;
        [app run];
    }
    return 0;
}
