#import "Viewer.h"
#import "CompareView.h"
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>

@implementation Viewer (Files)
- (void)exportImage:(id)sender {
    (void)sender;
    NSSavePanel *panel=[NSSavePanel savePanel];
    panel.nameFieldStringValue=@"depth-foundry.png";
    panel.allowedContentTypes=@[UTTypePNG];
    NSBitmapImageRep *bitmap=(NSBitmapImageRep *)FrameImage(&frame).representations.firstObject;
    NSData *data=[bitmap representationUsingType:NSBitmapImageFileTypePNG properties:@{}];
    [panel beginSheetModalForWindow:self.window completionHandler:^(NSModalResponse response) {
        if (response==NSModalResponseOK && ![data writeToURL:panel.URL options:NSDataWritingAtomic error:NULL]) Alert(self.window,@"Could not save the image.");
    }];
}
- (void)exportRaw:(id)sender {
    (void)sender;
    NSSavePanel *panel=[NSSavePanel savePanel];
    panel.nameFieldStringValue=@"depth-foundry.ppm";
    panel.allowedContentTypes=@[[UTType typeWithFilenameExtension:@"ppm"] ?: UTTypeData];
    [panel beginSheetModalForWindow:self.window completionHandler:^(NSModalResponse response) {
        if (response==NSModalResponseOK && !write_ppm(&self->frame,panel.URL.fileSystemRepresentation)) Alert(self.window,@"Could not save the image.");
    }];
}
- (void)openMesh:(id)sender {
    (void)sender;
    NSOpenPanel *panel=[NSOpenPanel openPanel];
    panel.allowedContentTypes=@[[UTType typeWithFilenameExtension:@"obj"] ?: UTTypeData];
    [panel beginSheetModalForWindow:self.window completionHandler:^(NSModalResponse response) {
        if (response!=NSModalResponseOK) return;
        if (scene_add_obj(&self->scene,panel.URL.fileSystemRepresentation)) [self refresh];
        else Alert(self.window,@"Could not import. Use a triangulated OBJ with at most 50,000 faces and keep the scene within eight objects.");
    }];
}

/* 先选基准 OBJ（保持原坐标），再选改版 OBJ，进入双版校准/正交校样。
   两份 OBJ 必须使用相同长度单位，应用不做单位换算。 */
- (void)openComparison:(id)sender {
    (void)sender;
    NSOpenPanel *basePanel=[NSOpenPanel openPanel];
    basePanel.message=@"选择基准 OBJ（保持文件原坐标，不改动）";
    basePanel.allowedContentTypes=@[[UTType typeWithFilenameExtension:@"obj"] ?: UTTypeData];
    [basePanel beginSheetModalForWindow:self.window completionHandler:^(NSModalResponse baseResponse) {
        if (baseResponse!=NSModalResponseOK) return;
        NSURL *baseURL=basePanel.URL;
        NSOpenPanel *revisedPanel=[NSOpenPanel openPanel];
        revisedPanel.message=@"选择改版 OBJ（与基准使用相同长度单位）";
        revisedPanel.allowedContentTypes=@[[UTType typeWithFilenameExtension:@"obj"] ?: UTTypeData];
        [revisedPanel beginSheetModalForWindow:self.window completionHandler:^(NSModalResponse revisedResponse) {
            if (revisedResponse!=NSModalResponseOK) return;
            [CompareView beginWithWindow:self.window
                                basePath:baseURL.path
                             revisedPath:revisedPanel.URL.path];
        }];
    }];
}
@end
