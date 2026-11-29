#import <Cocoa/Cocoa.h>
#import "foundry.h"

@interface Viewer : NSView {
@public
    Scene scene;
    ShadowAccel accel;
    Frame frame;
    float yaw, pitch, radius;
    float light_yaw, light_pitch;
    Mode mode;
    uint16_t selection;
    bool shadows;
}
@property (weak) NSTextField *status;
- (void)refresh;
- (void)changeMode:(NSSegmentedControl *)sender;
- (void)resetCamera:(id)sender;
- (void)toggleShadows:(NSButton *)sender;
- (void)rotateLight:(NSButton *)sender;
- (void)rebuildAccel;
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
