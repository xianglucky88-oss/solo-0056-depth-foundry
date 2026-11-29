#import <Cocoa/Cocoa.h>
#import "foundry.h"

@interface Viewer : NSView {
@public
    Scene scene;
    Frame frame;
    float yaw, pitch, radius;
    Mode mode;
    uint16_t selection;
    ClipPlane plane;
    float plane_yaw, plane_pitch;
    bool picked_cap;
}
@property (weak) NSTextField *status;
- (void)refresh;
- (void)changeMode:(NSSegmentedControl *)sender;
- (void)resetCamera:(id)sender;
- (void)toggleSection:(NSButton *)sender;
- (void)flipSection:(id)sender;
- (void)movePlane:(NSSlider *)sender;
- (void)tiltPlane:(NSSlider *)sender;
- (void)turnPlane:(NSSlider *)sender;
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
