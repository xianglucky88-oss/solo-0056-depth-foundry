#import "Viewer.h"
#include <math.h>

@implementation Viewer (Pointer)

/* 把指针在视图中的位置换算成当前绘图区实际 backing 像素坐标。 */
- (BOOL)pointerPixel:(NSEvent *)event x:(int *)px y:(int *)py {
    NSPoint local=[self convertPoint:event.locationInWindow fromView:nil];
    NSPoint backing=[self convertPointToBacking:local];
    int x=(int)floor(backing.x), y=(int)floor(backing.y);
    if (x<0 || y<0 || x>=draw_width || y>=draw_height) return NO;
    *px=x; *py=y;
    return YES;
}

- (void)mouseDown:(NSEvent *)event {
    /* 取点钉在按下时屏上那次画面的视角令牌上；新绘图区首帧未呈现时拒绝取点。 */
    if (view_token==0) return;
    int x=0,y=0;
    if (![self pointerPixel:event x:&x y:&y]) {
        /* 点到绘图区外：照常清除选择。 */
        selection=0;
        [self updateStatus];
        [self requestFrame:RENDER_FINE];
        return;
    }
    RenderParams params=[self currentParams];
    /* 同一画面连续取点，last_pick_id 单调推进；只有最后一次结果会被接受。
       若令牌在此期间失效，结果送达时会在 applyPick: 被令牌比对拦下。 */
    last_pick_id=scheduler_request_pick(scheduler,&params,view_token,x,y);
}

- (void)mouseDragged:(NSEvent *)event {
    dragging=YES;
    yaw-=event.deltaX*.012f;
    pitch=fmaxf(-1.35f,fminf(1.35f,pitch+event.deltaY*.012f));
    /* 拖动中只看粗览；即使上一轮精绘没结束也能立刻再拖，旧请求被新令牌作废。 */
    [self requestFrame:RENDER_COARSE];
    [self updateStatus];
}

- (void)mouseUp:(NSEvent *)event {
    (void)event;
    if (!dragging) return;
    dragging=NO;
    /* 松手后自动补齐最新视角的精细画面；更早请求、更晚完成的粗览无法盖回。 */
    [self requestFrame:RENDER_FINE];
    [self updateStatus];
}

- (void)scrollWheel:(NSEvent *)event {
    radius=fmaxf(1.4f,fminf(13,radius-event.scrollingDeltaY*.075f));
    [self requestFrame:dragging ? RENDER_COARSE : RENDER_FINE];
}
@end
