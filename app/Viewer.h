#import <Cocoa/Cocoa.h>
#import "foundry.h"
#import "scheduler.h"

@interface Viewer : NSView {
@public
    Scene scene;
    Frame *display;              /* 调度器产出、当前正在屏上显示的帧 */
    Scheduler *scheduler;
    float yaw, pitch, radius;
    Mode mode;
    uint16_t selection;

    uint64_t view_token;         /* 屏上画面的视角快照令牌；0 表示尚无可用画面 */
    uint64_t last_pick_id;       /* 最近一次取点，连续取点时只认最后一次 */
    int draw_width, draw_height; /* 最近一次请求使用的绘图区实际像素尺寸 */
    BOOL dragging;
}
@property (weak) NSTextField *status;
- (void)refresh;
- (void)requestFrame:(RenderQuality)quality;
- (void)changeMode:(NSSegmentedControl *)sender;
- (void)resetCamera:(id)sender;
- (void)viewDrawableChanged;
- (void)applyPick:(const PickResult *)result;
- (void)presentFrame:(const FrameResult *)result;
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
