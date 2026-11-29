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
        if (scene_add_obj(&self->scene,panel.URL.fileSystemRepresentation)) { [self refresh]; }
        else Alert(self.window,@"Could not import. Use a triangulated OBJ with at most 50,000 faces and keep the scene within eight objects.");
    }];
}
- (void)openRevision:(id)sender {
    (void)sender;
    if (!checkpoint.active) { Alert(self.window,@"Click an inspect_ surface to record a checkpoint before importing a revision."); return; }
    NSOpenPanel *panel=[NSOpenPanel openPanel];
    panel.message=@"Choose the revised OBJ that replaces the checkpoint's object.";
    panel.allowedContentTypes=@[[UTType typeWithFilenameExtension:@"obj"] ?: UTTypeData];
    [panel beginSheetModalForWindow:self.window completionHandler:^(NSModalResponse response) {
        if (response!=NSModalResponseOK) return;
        if (!scene_replace_obj(&self->scene,self->checkpoint.object,panel.URL.fileSystemRepresentation,self->checkpoint.group)) {
            Alert(self.window,@"Could not import the revision; the mesh, checkpoint and camera were kept. Use a triangulated OBJ whose inspect_ group appears on exactly one non-degenerate face.");
            return;
        }
        checkpoint_update(&self->checkpoint,&self->scene);
        [self refresh];
    }];
}
@end
