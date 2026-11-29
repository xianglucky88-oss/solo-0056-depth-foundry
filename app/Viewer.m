#import "Viewer.h"

static void FrameCallbackTrampoline(const FrameResult *result, void *context);
static void PickCallbackTrampoline(const PickResult *result, void *context);

@implementation Viewer
- (instancetype)initWithFrame:(NSRect)bounds {
    if (!(self=[super initWithFrame:bounds])) return nil;
    if (!sample_scene(&scene)) return nil;
    scheduler=scheduler_create(FrameCallbackTrampoline,PickCallbackTrampoline,(__bridge void *)self);
    if (!scheduler) { scene_destroy(&scene); return nil; }
    [self resetCamera:nil];
    return self;
}

- (void)dealloc {
    [[NSNotificationCenter defaultCenter] removeObserver:self];
    scheduler_destroy(scheduler);
    if (display) frame_free(display);
    scene_destroy(&scene);
}

- (BOOL)isFlipped { return YES; }
- (BOOL)acceptsFirstResponder { return YES; }

- (Camera)currentCamera { return orbit(yaw,pitch,radius,1.6f); }

- (RenderParams)currentParams {
    RenderParams params;
    params.scene=&scene;
    params.camera=[self currentCamera];
    params.mode=mode;
    params.selected=selection;
    params.width=draw_width;
    params.height=draw_height;
    return params;
}

/* 绘图区实际像素尺寸（backing 像素），变化即视为新绘图区。 */
- (void)viewDrawableChanged {
    NSSize backing=[self convertSizeToBacking:[self bounds].size];
    int width=(int)floor(backing.width), height=(int)floor(backing.height);
    if ((width==draw_width && height==draw_height && view_token!=0) || width<1 || height<1) return;
    /* 新绘图区的画面呈现之前，旧令牌作废，取点一律不接受。 */
    view_token=0;
    draw_width=width; draw_height=height;
    scheduler_purge(scheduler);
    [self requestFrame:dragging ? RENDER_COARSE : RENDER_FINE];
}

- (void)viewDidMoveToWindow {
    [super viewDidMoveToWindow];
    self.postsFrameChangedNotifications=YES;
    NSNotificationCenter *center=[NSNotificationCenter defaultCenter];
    [center addObserver:self selector:@selector(viewDrawableChanged)
        name:NSViewFrameDidChangeNotification object:self];
    if (self.window) {
        [center addObserver:self selector:@selector(viewDrawableChanged)
            name:NSWindowDidChangeBackingPropertiesNotification object:self.window];
    }
    [self viewDrawableChanged];
}

- (void)requestFrame:(RenderQuality)quality {
    if (draw_width<1 || draw_height<1) return;
    RenderParams params=[self currentParams];
    view_token=scheduler_request_frame(scheduler,&params,quality);
}

- (void)refresh {
    [self requestFrame:dragging ? RENDER_COARSE : RENDER_FINE];
    [self updateStatus];
}

- (void)updateStatus {
    NSString *hint=dragging ? @"Coarse preview while orbiting - release for full detail"
                            : @"Drag to orbit - Scroll to zoom - Click a surface to select";
    self.status.stringValue = selection
        ? [NSString stringWithFormat:@"Selected - %s - %@",scene.objects[selection-1].name,hint]
        : hint;
}

- (void)presentFrame:(const FrameResult *)result {
    /* 回调在工作线程，封送回主线程后再触碰任何 AppKit 状态。
       dealloc 先 join 工作线程，因此调度器存活期间不会在主线程遇到已释放的 self；
       弱引用仅用于避免延迟 block 形成保留环。 */
    __weak Viewer *weakSelf = self;
    dispatch_async(dispatch_get_main_queue(),^{
        Viewer *strongSelf = weakSelf;
        if (!strongSelf) return;
        Frame *incoming=result->frame;
        /* 只接受当前视角快照：更晚的粗览/精绘到达后，旧帧即使晚完成也不能盖回。 */
        if (result->view_token!=strongSelf->view_token) {
            scheduler_recycle(strongSelf->scheduler,incoming);
            return;
        }
        Frame *previous=strongSelf->display;
        strongSelf->display=incoming;
        if (previous) scheduler_recycle(strongSelf->scheduler,previous);
        strongSelf.needsDisplay=YES;
    });
}

- (void)applyPick:(const PickResult *)result {
    __weak Viewer *weakSelf = self;
    dispatch_async(dispatch_get_main_queue(),^{
        Viewer *strongSelf = weakSelf;
        if (!strongSelf) return;
        /* 同一画面连续取点，只有最后一次能改选择；令牌不符（已切走/回旧角度）一律忽略。 */
        if (result->pick_id!=strongSelf->last_pick_id || result->view_token!=strongSelf->view_token) return;
        strongSelf->selection=result->owner;
        [strongSelf updateStatus];
        /* 选中轮廓属于当前视角画面的一部分，用新令牌重绘。 */
        [strongSelf requestFrame:RENDER_FINE];
    });
}

- (void)drawRect:(NSRect)dirty {
    [super drawRect:dirty];
    if (!display) return;
    [FrameImage(display) drawInRect:[self bounds] fromRect:NSZeroRect
        operation:NSCompositingOperationSourceOver fraction:1.0 respectFlipped:YES hints:nil];
}

- (void)changeMode:(NSSegmentedControl *)sender {
    mode=(Mode)sender.selectedSegment;
    [self refresh];
}

- (void)resetCamera:(id)sender {
    (void)sender;
    yaw=.37f; pitch=.33f; radius=5.8f; selection=0;
    dragging=NO;
    [self refresh];
}
@end

static void FrameCallbackTrampoline(const FrameResult *result, void *context) {
    [(__bridge Viewer *)context presentFrame:result];
}
static void PickCallbackTrampoline(const PickResult *result, void *context) {
    [(__bridge Viewer *)context applyPick:result];
}
