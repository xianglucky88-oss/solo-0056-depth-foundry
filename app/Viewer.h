#import <Cocoa/Cocoa.h>
#import "foundry.h"

@interface Viewer : NSView {
@public
    Scene scene;
    Frame frame;
    double yaw, pitch, radius;
    Mode mode;
    Camera camera;
    NSInteger selection;       /* 0-based node index, -1 when nothing selected */
    NSInteger axis;            /* 0..3 selected local axis */
}
@property (weak) NSTextField *status;
- (void)refresh;
- (void)changeMode:(NSSegmentedControl *)sender;
- (void)resetCamera:(id)sender;
- (void)setAxis:(NSSegmentedControl *)sender;
- (void)reparent:(id)sender;
- (void)detach:(id)sender;
- (void)trialMove:(id)sender;
- (void)notify:(NSString *)message;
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
