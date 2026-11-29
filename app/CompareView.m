#import "CompareView.h"
#include <math.h>
#include <string.h>

typedef NS_ENUM(NSInteger, ComparePhase) { PHASE_CALIBRATE, PHASE_PROOF };

#define CALIB_VIEW_W 370
#define CALIB_VIEW_H 440
#define CALIB_LEFT_X 10
#define CALIB_GAP 10
#define CALIB_RIGHT_X (CALIB_LEFT_X+CALIB_VIEW_W+CALIB_GAP)
#define PROOF_H 440
#define PROOF_OFFSET_Y 44

@interface CompareView () {
    Compare *_compare;
    Frame _baseFrame;
    Frame _revisedFrame;
    Proof _proof;
    ComparePhase _phase;
    NSTextField *_locateField;
    NSTextField *_depthField;
    NSTextField *_pairLabel;
    NSTextField *_legend;
    NSButton *_confirmButton;
    NSButton *_proofButton;
    NSButton *_backButton;
    BOOL _dragging;
    int _dragSide;
    NSPoint _downPoint;
    BOOL _movedWhileDown;
}
@end

@implementation CompareView

+ (void)beginWithWindow:(NSWindow *)window basePath:(NSString *)basePath revisedPath:(NSString *)revisedPath {
    CompareView *view=[[CompareView alloc] initWithFrame:window.contentView.bounds
                                                basePath:basePath
                                             revisedPath:revisedPath];
    if (!view) {
        Alert(window,@"无法打开两份 OBJ。请使用三角化、顶点/面数不超过 50,000 的文件，并确认两份使用相同长度单位。");
        return;
    }
    view.hostWindow=window;
    /* 保住普通场景的完整子视图层级（取景视图、工具栏、状态栏），退出时原样恢复 */
    view.restoredSubviews=[window.contentView.subviews copy];
    for (NSView *sub in window.contentView.subviews) [sub removeFromSuperview];
    [window.contentView addSubview:view];
}

- (instancetype)initWithFrame:(NSRect)frame basePath:(NSString *)basePath revisedPath:(NSString *)revisedPath {
    if (!(self=[super initWithFrame:frame])) return nil;
    _compare=compare_open(basePath.fileSystemRepresentation,revisedPath.fileSystemRepresentation);
    if (!_compare) return nil;
    if (!frame_init(&_baseFrame,CALIB_VIEW_W,CALIB_VIEW_H)
        || !frame_init(&_revisedFrame,CALIB_VIEW_W,CALIB_VIEW_H)
        || !proof_init(&_proof,760,PROOF_H)) {
        compare_close(_compare);
        _compare=NULL;
        return nil;
    }
    _phase=PHASE_CALIBRATE;
    [self buildControls];
    [self refreshCalib];
    return self;
}

- (void)dealloc {
    frame_destroy(&_baseFrame);
    frame_destroy(&_revisedFrame);
    proof_destroy(&_proof);
    if (_compare) compare_close(_compare);
}

- (BOOL)isFlipped { return YES; }

- (void)buildControls {
    NSTextField *status=[NSTextField labelWithString:@""];
    status.frame=NSMakeRect(12,524,736,18);
    [self addSubview:status];
    self.statusLine=status;

    _locateField=[NSTextField textFieldWithString:[NSString stringWithFormat:@"%.4g",_compare->locate_tolerance]];
    _locateField.frame=NSMakeRect(10,488,90,24);
    _locateField.toolTip=@"定位容差（基准 OBJ 长度单位）";
    [self addSubview:_locateField];
    NSTextField *locateTitle=[NSTextField labelWithString:@"定位容差"];
    locateTitle.frame=NSMakeRect(10,512,90,16);
    [self addSubview:locateTitle];

    _depthField=[NSTextField textFieldWithString:[NSString stringWithFormat:@"%.4g",_compare->depth_tolerance]];
    _depthField.frame=NSMakeRect(110,488,90,24);
    _depthField.toolTip=@"深度容差（基准 OBJ 长度单位）";
    [self addSubview:_depthField];
    NSTextField *depthTitle=[NSTextField labelWithString:@"深度容差"];
    depthTitle.frame=NSMakeRect(110,512,90,16);
    [self addSubview:depthTitle];

    _pairLabel=[NSTextField labelWithString:@""];
    _pairLabel.frame=NSMakeRect(220,512,200,16);
    [self addSubview:_pairLabel];

    _confirmButton=[NSButton buttonWithTitle:@"确认校准" target:self action:@selector(confirmAlign:)];
    _confirmButton.frame=NSMakeRect(430,488,100,26);
    [self addSubview:_confirmButton];

    NSButton *remove=[NSButton buttonWithTitle:@"删除末对" target:self action:@selector(removePair:)];
    remove.frame=NSMakeRect(538,488,90,26);
    [self addSubview:remove];

    _proofButton=[NSButton buttonWithTitle:@"进入校样" target:self action:@selector(enterProof:)];
    _proofButton.frame=NSMakeRect(636,488,100,26);
    [self addSubview:_proofButton];

    NSButton *backButton=[NSButton buttonWithTitle:@"返回校准" target:self action:@selector(backToCalib:)];
    backButton.frame=NSMakeRect(636,456,100,26);
    backButton.hidden=YES;
    [self addSubview:backButton];
    _backButton=backButton;

    NSButton *exitButton=[NSButton buttonWithTitle:@"退出校样" target:self action:@selector(exitCompare:)];
    exitButton.frame=NSMakeRect(636,8,100,26);
    [self addSubview:exitButton];

    _legend=[NSTextField labelWithString:@""];
    _legend.frame=NSMakeRect(12,8,600,32);
    _legend.lineBreakMode=NSLineBreakByWordWrapping;
    [self addSubview:_legend];
}

- (void)readTolerances {
    float locate=_locateField.floatValue;
    float depth=_depthField.floatValue;
    if (locate>0 && isfinite(locate)) _compare->locate_tolerance=locate;
    if (depth>0 && isfinite(depth)) _compare->depth_tolerance=depth;
}

#pragma mark - 校准阶段

- (void)refreshCalib {
    compare_render_calib(_compare,&_baseFrame,&_revisedFrame);
    _pairLabel.stringValue=[NSString stringWithFormat:@"完整定位点对：%zu / 至少 3 对（共 %zu 个槽位）",
        compare_complete_pairs(_compare),_compare->pair_count];
    NSMutableString *state=[NSMutableString string];
    [state appendString:_compare->aligned
        ? [NSString stringWithFormat:@"已生效对齐（最大残差 %.4g）。",_compare->last_max_distance]
        : @"尚未对齐。"];
    [state appendString:@"在两边同一部位各点一下组成一对；拖动转动、滚轮拉近。"];
    /* 仅在校准确实被尝试且失败时附带原因，避免初始状态显示误导信息 */
    if (_compare->pair_count>0 && _compare->last_status!=ALIGN_OK)
        [state appendFormat:@" %s",align_message(_compare->last_status)];
    self.statusLine.stringValue=state;
    _proofButton.enabled=_compare->aligned;
    [self setNeedsDisplay:YES];
}

- (void)confirmAlign:(id)sender {
    (void)sender;
    [self readTolerances];
    AlignStatus status=compare_confirm(_compare);
    [self refreshCalib];
    if (status!=ALIGN_OK)
        Alert(self.hostWindow,[NSString stringWithUTF8String:align_message(status)]);
}

- (void)removePair:(id)sender {
    (void)sender;
    compare_pop_pair(_compare);
    [self refreshCalib];
}

- (int)sideAtPoint:(NSPoint)point {
    if (point.y>=CALIB_VIEW_H) return -1;
    return point.x<CALIB_RIGHT_X ? 0 : 1;
}

- (void)addAnchorAt:(NSPoint)point side:(int)side {
    int x=(int)floor(point.x-(side?CALIB_RIGHT_X:CALIB_LEFT_X));
    int y=(int)floor(point.y);
    if (x<0 || x>=CALIB_VIEW_W || y<0 || y>=CALIB_VIEW_H) return;
    RayHit hit=compare_pick(_compare,side,x,y,CALIB_VIEW_W,CALIB_VIEW_H);
    if (!hit.hit) {
        self.statusLine.stringValue=@"指针没有落在可见表面上（背面或近裁后的表面不可选），请换一个部位。";
        return;
    }
    AnchorPair *pair=NULL;
    for (size_t i=0;i<_compare->pair_count;i++)
        if (side==0 ? !_compare->pairs[i].have_base : !_compare->pairs[i].have_revised) { pair=&_compare->pairs[i]; break; }
    if (!pair) {
        if (_compare->pair_count>=COMPARE_PAIR_LIMIT) { Alert(self.hostWindow,@"定位点对已达上限（32 对），请先删除。"); return; }
        pair=&_compare->pairs[_compare->pair_count++];
    }
    if (side==0) { pair->base=hit.point; pair->have_base=true; }
    else { pair->revised=hit.point; pair->have_revised=true; }
    [self refreshCalib];
}

#pragma mark - 校样阶段

- (void)enterProof:(id)sender {
    (void)sender;
    if (!_compare->aligned) { Alert(self.hostWindow,@"请先完成校准（至少三对非共线定位点且通过容差）。"); return; }
    [self readTolerances];
    _phase=PHASE_PROOF;
    _confirmButton.enabled=NO;
    _backButton.hidden=NO;
    _legend.stringValue=@"图例：橙=改版更近（前移/添料） 青=改版更远（后退/缺料） 灰=深度一致 蓝=仅基准（缺料） 红=仅改版（添料）。单击像素读取两版深度。";
    [self refreshProof];
}

- (void)backToCalib:(id)sender {
    (void)sender;
    /* 返回校准后定位点仍在（存于各自模型文件坐标），可继续检查、补点或删对 */
    _phase=PHASE_CALIBRATE;
    _confirmButton.enabled=YES;
    _backButton.hidden=YES;
    _legend.stringValue=@"";
    [self refreshCalib];
}

- (Camera)proofCamera {
    return ortho_camera(_compare->proof_target,_compare->proof_yaw,_compare->proof_pitch,
                        _compare->orbit_radius,_compare->proof_zoom);
}

- (void)refreshProof {
    proof_render(&_proof,_compare,[self proofCamera]);
    self.statusLine.stringValue=[NSString stringWithFormat:
        @"正交校样 · 深度从过相机且垂直视线的平面起算（单位同基准 OBJ）· 拖动转动、滚轮缩放 · 深度容差 %.4g",
        _compare->depth_tolerance];
    [self setNeedsDisplay:YES];
}

- (void)readProofPixel:(int)x y:(int)y {
    if (x<0 || y<0 || x>=_proof.width || y>=_proof.height) return;
    float bz,rz,delta;
    ProofClass kind=proof_classify(&_proof,x,y,&bz,&rz,&delta);
    NSString *text;
    switch (kind) {
        case PROOF_BASE_ONLY:
            text=[NSString stringWithFormat:@"像素(%d,%d) 仅基准可见，基准深度 %.4g（改版缺料）。",x,y,bz]; break;
        case PROOF_REVISED_ONLY:
            text=[NSString stringWithFormat:@"像素(%d,%d) 仅改版可见，改版深度 %.4g（改版添料）。",x,y,rz]; break;
        case PROOF_NEAR:
            text=[NSString stringWithFormat:@"像素(%d,%d) 两版均可见：基准 %.4g，改版 %.4g，差值 %.4g（改版更近）。",x,y,bz,rz,delta]; break;
        case PROOF_FAR:
            text=[NSString stringWithFormat:@"像素(%d,%d) 两版均可见：基准 %.4g，改版 %.4g，差值 %.4g（改版更远）。",x,y,bz,rz,delta]; break;
        case PROOF_MATCH:
            text=[NSString stringWithFormat:@"像素(%d,%d) 两版均可见：基准 %.4g，改版 %.4g，差值 %.4g（深度一致）。",x,y,bz,rz,delta]; break;
        default:
            text=[NSString stringWithFormat:@"像素(%d,%d) 两版都没有表面，保留背景。",x,y]; break;
    }
    self.statusLine.stringValue=text;
}

- (void)exitCompare:(id)sender {
    (void)sender;
    NSArray<NSView *> *restored=self.restoredSubviews;
    [self removeFromSuperview];
    if (restored) {
        for (NSView *sub in restored) [self.hostWindow.contentView addSubview:sub];
        for (NSView *sub in restored)
            if ([sub respondsToSelector:@selector(refresh)]) [(id)sub performSelector:@selector(refresh)];
    }
}

#pragma mark - 指针与取景

- (void)mouseDown:(NSEvent *)event {
    NSPoint point=[self convertPoint:event.locationInWindow fromView:nil];
    if (_phase==PHASE_PROOF) {
        if (point.y>=PROOF_OFFSET_Y && point.y<PROOF_OFFSET_Y+PROOF_H)
            [self readProofPixel:(int)floor(point.x) y:(int)floor(point.y-PROOF_OFFSET_Y)];
        return;
    }
    int side=[self sideAtPoint:point];
    if (side<0) { _dragging=NO; return; }
    /* 记录按下位置，区分“点击加锚点”与“拖拽转动取景”，避免拖拽误加锚点 */
    _dragging=YES; _dragSide=side;
    _downPoint=point; _movedWhileDown=NO;
}

- (void)mouseDragged:(NSEvent *)event {
    NSPoint point=[self convertPoint:event.locationInWindow fromView:nil];
    float dx=point.x-_downPoint.x, dy=point.y-_downPoint.y;
    if (dx*dx+dy*dy>16) _movedWhileDown=YES;
    if (_phase==PHASE_PROOF) {
        _compare->proof_yaw-=event.deltaX*.012f;
        _compare->proof_pitch=fmaxf(-1.4f,fminf(1.4f,_compare->proof_pitch+event.deltaY*.012f));
        [self refreshProof];
        return;
    }
    if (!_dragging) return;
    if (_dragSide==0) {
        _compare->base_yaw-=event.deltaX*.012f;
        _compare->base_pitch=fmaxf(-1.4f,fminf(1.4f,_compare->base_pitch+event.deltaY*.012f));
    } else {
        _compare->revised_yaw-=event.deltaX*.012f;
        _compare->revised_pitch=fmaxf(-1.4f,fminf(1.4f,_compare->revised_pitch+event.deltaY*.012f));
    }
    [self refreshCalib];
}

- (void)mouseUp:(NSEvent *)event {
    (void)event;
    if (_dragging && _phase==PHASE_CALIBRATE && !_movedWhileDown)
        [self addAnchorAt:_downPoint side:_dragSide];
    _dragging=NO;
}

- (void)scrollWheel:(NSEvent *)event {
    if (_phase==PHASE_CALIBRATE) {
        NSPoint point=[self convertPoint:event.locationInWindow fromView:nil];
        int side=[self sideAtPoint:point];
        if (side<0) return;
        float current=side==0 ? _compare->base_zoom : _compare->revised_zoom;
        float next=fmaxf(.4f,fminf(6,current-event.scrollingDeltaY*.02f));
        if (side==0) _compare->base_zoom=next; else _compare->revised_zoom=next;
        [self refreshCalib];
    } else {
        _compare->proof_zoom=fmaxf(.4f,fminf(6,_compare->proof_zoom-event.scrollingDeltaY*.02f));
        [self refreshProof];
    }
}

#pragma mark - 绘制

- (void)drawRect:(NSRect)dirty {
    (void)dirty;
    [NSColor.windowBackgroundColor setFill];
    NSRectFill(self.bounds);
    if (_phase==PHASE_CALIBRATE) {
        [FrameImage(&_baseFrame) drawInRect:NSMakeRect(CALIB_LEFT_X,0,CALIB_VIEW_W,CALIB_VIEW_H) fromRect:NSZeroRect
                                  operation:NSCompositingOperationSourceOver fraction:1 respectFlipped:YES hints:nil];
        [FrameImage(&_revisedFrame) drawInRect:NSMakeRect(CALIB_RIGHT_X,0,CALIB_VIEW_W,CALIB_VIEW_H) fromRect:NSZeroRect
                                     operation:NSCompositingOperationSourceOver fraction:1 respectFlipped:YES hints:nil];
        NSDictionary *attrs=@{NSFontAttributeName:[NSFont boldSystemFontOfSize:13],NSForegroundColorAttributeName:NSColor.whiteColor};
        [@"基准（原坐标，不改动）" drawAtPoint:NSMakePoint(CALIB_LEFT_X+6,8) withAttributes:attrs];
        [@"改版（仅刚体转动+平移）" drawAtPoint:NSMakePoint(CALIB_RIGHT_X+6,8) withAttributes:attrs];
    } else {
        NSBitmapImageRep *bitmap=[[NSBitmapImageRep alloc] initWithBitmapDataPlanes:NULL
            pixelsWide:_proof.width pixelsHigh:_proof.height bitsPerSample:8 samplesPerPixel:3 hasAlpha:NO
            isPlanar:NO colorSpaceName:NSDeviceRGBColorSpace bytesPerRow:_proof.width*3 bitsPerPixel:24];
        memcpy(bitmap.bitmapData,_proof.rgb,(size_t)_proof.width*_proof.height*3);
        NSImage *image=[[NSImage alloc] initWithSize:NSMakeSize(_proof.width,_proof.height)];
        [image addRepresentation:bitmap];
        [image drawInRect:NSMakeRect(0,PROOF_OFFSET_Y,760,PROOF_H) fromRect:NSZeroRect
               operation:NSCompositingOperationSourceOver fraction:1 respectFlipped:YES hints:nil];
    }
}

@end
