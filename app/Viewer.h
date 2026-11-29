#import <Cocoa/Cocoa.h>
#import "foundry.h"

@interface Viewer : NSView {
@public
    Scene scene;
    Frame frame;
    float yaw, pitch, radius;
    Mode mode;
    uint16_t selection;
    BOOL measuring;
    Measurement measurement;
}
@property (weak) NSTextField *status;
@property (weak) NSButton *measureButton;
- (void)refresh;
- (void)changeMode:(NSSegmentedControl *)sender;
- (void)resetCamera:(id)sender;
- (void)toggleMeasure:(NSButton *)sender;
- (void)clearMeasure:(id)sender;
@end

@interface Viewer (Files)
- (void)exportImage:(id)sender;
- (void)exportRaw:(id)sender;
- (void)openMesh:(id)sender;
@end

@interface Viewer (Pointer)
- (void)handleSurfaceClick:(NSEvent *)event atX:(int)x y:(int)y;
@end

NSImage *FrameImage(const Frame *frame);
void Alert(NSWindow *window, NSString *message);
void InstallMenu(void);
NSWindow *BuildWindow(void);
