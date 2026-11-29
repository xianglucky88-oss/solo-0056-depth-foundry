#import "Viewer.h"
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
        if (scene_add_obj(&self->scene,panel.URL.fileSystemRepresentation)) {
            if (self->inspecting && self->selection) {
                OverlapReport next;
                if (overlap_analyze(&self->scene.objects[self->selection-1].mesh,&next)) {
                    if (self->overlap_ready) overlap_destroy(&self->overlap);
                    self->overlap=next;
                    self->overlap_ready=true;
                    self->picked_count=0;
                }
            }
            [self refresh];
        }
        else Alert(self.window,@"Could not import. Use a triangulated OBJ with at most 50,000 faces and keep the scene within eight objects.");
    }];
}
@end
