#import <Cocoa/Cocoa.h>
#import "foundry.h"

@interface Viewer : NSView {
@public
    Scene scene;
    Frame frame;
    float yaw, pitch, radius;
    Mode mode;
    uint16_t selection;
    /* Paint session state. */
    size_t paintMaterial;
    Color paintColor;
    Camera strokeCamera;
    bool stroking;
    int lastX, lastY;
}
@property (weak) NSTextField *status;
@property (weak) NSPopUpButton *materialPopup;
@property (weak) NSColorWell *colorWell;
- (void)refresh;
- (void)changeMode:(NSSegmentedControl *)sender;
- (void)changeMaterial:(NSPopUpButton *)sender;
- (void)changeColor:(NSColorWell *)sender;
- (void)resetCamera:(id)sender;
- (void)syncMaterialPopup;
- (BOOL)paintActive;
- (Camera)currentCamera;
- (int)screenX:(NSPoint)point;
- (int)screenY:(NSPoint)point;
- (void)beginStrokeAt:(NSPoint)point;
- (void)extendStrokeTo:(NSPoint)point;
- (void)endStroke;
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
