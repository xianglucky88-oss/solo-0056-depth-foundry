#import <Cocoa/Cocoa.h>
#import "foundry.h"

/* 双版校准与正交校样视图：进入时接管窗口内容，退出后恢复普通场景。 */
@interface CompareView : NSView
@property (weak) NSWindow *hostWindow;
@property (copy) NSArray<NSView *> *restoredSubviews;
@property (weak) NSTextField *statusLine;

+ (void)beginWithWindow:(NSWindow *)window basePath:(NSString *)basePath revisedPath:(NSString *)revisedPath;
- (instancetype)initWithFrame:(NSRect)frame
                     basePath:(NSString *)basePath
                  revisedPath:(NSString *)revisedPath;
@end
