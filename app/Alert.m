#import "Viewer.h"

void Alert(NSWindow *window,NSString *message) {
    NSAlert *alert=[[NSAlert alloc] init];
    alert.messageText=message;
    [alert beginSheetModalForWindow:window completionHandler:nil];
}
