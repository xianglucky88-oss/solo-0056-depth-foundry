#import <Cocoa/Cocoa.h>
#import "foundry.h"

@interface Viewer : NSView {
@public
    Scene scene;
    Frame frame;
    float yaw, pitch, radius;
    Mode mode;
    uint16_t selection;
    bool inspect;
    float crease_degrees;
}
@property (weak) NSTextField *status;
- (void)refresh;
- (void)changeMode:(NSSegmentedControl *)sender;
- (void)toggleInspect:(NSButton *)sender;
- (void)changeCrease:(NSSlider *)sender;
- (void)resetCamera:(id)sender;
@end

@interface Viewer (Files)
- (void)exportImage:(id)sender;
- (void)exportRaw:(id)sender;
- (void)openMesh:(id)sender;
@end
NSImage *FrameImage(const Frame *frame);
void Alert(NSWindow *window, NSString *message);
void InstallMenu(void);
NSWindow *BuildWindow(void);
