#import "Viewer.h"
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>
#include <string.h>
#include <stdlib.h>

/* 在主线程把当前显示帧复制成独立、不再被调度器回收的稳定快照。 */
static Frame *CopyDisplayFrame(Frame *display) {
    if (!display) return NULL;
    Frame *copy = calloc(1, sizeof(Frame));
    if (!copy || !frame_init(copy, display->width, display->height)) {
        free(copy);
        return NULL;
    }
    size_t pixels = (size_t)display->width * display->height;
    memcpy(copy->rgb, display->rgb, pixels * 3);
    memcpy(copy->depth, display->depth, pixels * sizeof(float));
    memcpy(copy->owner, display->owner, pixels * sizeof(uint16_t));
    return copy;
}

@implementation Viewer (Files)
- (void)exportImage:(id)sender {
    (void)sender;
    if (!display) return;
    Frame *snapshot = CopyDisplayFrame(display);
    if (!snapshot) { Alert(self.window, @"Could not copy the current frame."); return; }
    NSSavePanel *panel=[NSSavePanel savePanel];
    panel.nameFieldStringValue=@"depth-foundry.png";
    panel.allowedContentTypes=@[UTTypePNG];
    NSBitmapImageRep *bitmap=(NSBitmapImageRep *)FrameImage(snapshot).representations.firstObject;
    NSData *data=[bitmap representationUsingType:NSBitmapImageFileTypePNG properties:@{}];
    [panel beginSheetModalForWindow:self.window completionHandler:^(NSModalResponse response) {
        if (response==NSModalResponseOK && ![data writeToURL:panel.URL options:NSDataWritingAtomic error:NULL])
            Alert(self.window,@"Could not save the image.");
        frame_free(snapshot);
    }];
}
- (void)exportRaw:(id)sender {
    (void)sender;
    if (!display) return;
    Frame *snapshot = CopyDisplayFrame(display);
    if (!snapshot) { Alert(self.window, @"Could not copy the current frame."); return; }
    NSSavePanel *panel=[NSSavePanel savePanel];
    panel.nameFieldStringValue=@"depth-foundry.ppm";
    panel.allowedContentTypes=@[[UTType typeWithFilenameExtension:@"ppm"] ?: UTTypeData]];
    [panel beginSheetModalForWindow:self.window completionHandler:^(NSModalResponse response) {
        if (response==NSModalResponseOK && !write_ppm(snapshot,panel.URL.fileSystemRepresentation))
            Alert(self.window,@"Could not save the image.");
        frame_free(snapshot);
    }];
}
- (void)openMesh:(id)sender {
    (void)sender;
    NSOpenPanel *panel=[NSOpenPanel openPanel];
    panel.allowedContentTypes=@[[UTType typeWithFilenameExtension:@"obj"] ?: UTTypeData]];
    [panel beginSheetModalForWindow:self.window completionHandler:^(NSModalResponse response) {
        if (response!=NSModalResponseOK) return;
        /* 场景会被工作线程读取：先等在途渲染结束，再改场景并使所有旧令牌失效。 */
        scheduler_flush(self->scheduler);
        if (scene_add_obj(&self->scene,panel.URL.fileSystemRepresentation)) {
            self->view_token=0;
            scheduler_purge(self->scheduler);
            [self refresh];
        } else {
            Alert(self.window,@"Could not import. Use a triangulated OBJ with at most 50,000 faces and keep the scene within eight objects.");
        }
    }];
}
@end
