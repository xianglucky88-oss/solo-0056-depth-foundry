#import "Viewer.h"
#include <math.h>

@implementation Viewer
- (instancetype)initWithFrame:(NSRect)bounds {
    if (!(self=[super initWithFrame:bounds])) return nil;
    if (!frame_init(&frame, 760, 480) || !sample_scene(&scene)) return nil;
    /* 默认水平切面，位于示例物体中部，法向朝上（切除上侧） */
    plane_yaw=0; plane_pitch=(float)M_PI_2;
    plane=(ClipPlane){.point={0,.95f,0},.normal={0,1,0},.active=false,.flip=false};
    picked_cap=false;
    [self resetCamera:nil];
    return self;
}
- (void)dealloc { frame_destroy(&frame); scene_destroy(&scene); }
- (BOOL)isFlipped { return YES; }
- (void)drawRect:(NSRect)dirty {
    [super drawRect:dirty];
    [FrameImage(&frame) drawInRect:self.bounds fromRect:NSZeroRect operation:NSCompositingOperationSourceOver fraction:1 respectFlipped:YES hints:nil];
}

/* 由偏航/俯仰重新计算切面法向，位置不变，切面始终固定在场景中 */
- (void)applyPlaneOrientation {
    float cp=cosf(plane_pitch);
    plane.normal=(Vec){cp*sinf(plane_yaw),sinf(plane_pitch),cp*cosf(plane_yaw)};
}

- (void)refresh {
    render(&frame,&scene,orbit(yaw,pitch,radius,1.6f),mode,selection,plane);
    if (selection) {
        const char *kind=picked_cap ? "section cut of" : "outer wall of";
        self.status.stringValue=[NSString stringWithFormat:@"Selected · %s · %s",kind,scene.objects[selection-1].name];
    } else {
        self.status.stringValue= plane.active
            ? @"Section active · drag to orbit · scroll to zoom · click a cut face or wall"
            : @"Drag to orbit · Scroll to zoom · Click a surface to select";
    }
    self.needsDisplay = YES;
}
- (void)changeMode:(NSSegmentedControl *)sender {
    mode=(Mode)sender.selectedSegment;
    [self refresh];
}
- (void)resetCamera:(id)sender {
    (void)sender;
    yaw=.37f; pitch=.33f; radius=5.8f; selection=0; picked_cap=false;
    [self refresh];
}
- (void)toggleSection:(NSButton *)sender {
    plane.active=sender.state==NSControlStateValueOn;
    selection=0; picked_cap=false;
    [self refresh];
}
- (void)flipSection:(id)sender {
    (void)sender;
    plane.flip=!plane.flip;
    [self refresh];
}
- (void)movePlane:(NSSlider *)sender {
    /* 沿当前法向平移切面，范围覆盖场景 */
    float offset=(sender.floatValue-0.5f)*4.0f;
    Vec base={0,.95f,0};
    plane.point=add(base,scale(plane.normal,offset));
    [self refresh];
}
- (void)tiltPlane:(NSSlider *)sender {
    plane_yaw=(sender.floatValue-0.5f)*2.0f*(float)M_PI;
    [self applyPlaneOrientation];
    [self refresh];
}
- (void)turnPlane:(NSSlider *)sender {
    plane_pitch=(sender.floatValue-0.5f)*(float)M_PI;
    [self applyPlaneOrientation];
    [self refresh];
}
@end
