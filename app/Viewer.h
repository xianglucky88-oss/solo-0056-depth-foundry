#import <Cocoa/Cocoa.h>
#import "foundry.h"

@interface Viewer : NSView {
@public
    Scene scene;
    Frame frame;
    Frame soloFrame;
    Plate plate;        /* valid only when hasPlate */
    BOOL hasPlate;
    BOOL solo;
    float yaw, pitch, radius;
    Mode mode;
    uint16_t selection;
}
@property (weak) NSTextField *status;
- (void)refresh;
- (void)changeMode:(NSSegmentedControl *)sender;
- (void)resetCamera:(id)sender;
@end

@interface Viewer (Files)
- (void)exportImage:(id)sender;
- (void)exportRaw:(id)sender;
- (void)openMesh:(id)sender;
@end

@interface Viewer (Plate)
- (void)savePlate:(id)sender;
- (void)openPlate:(id)sender;
- (void)closePlate:(id)sender;
- (void)toggleSolo:(id)sender;
@end

NSImage *FrameImage(const Frame *frame);
NSImage *SoloImage(const Frame *frame);
void Alert(NSWindow *window, NSString *message);
void InstallMenu(void);
NSWindow *BuildWindow(void);
