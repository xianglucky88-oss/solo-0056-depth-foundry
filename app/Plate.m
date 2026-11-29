#import "Viewer.h"
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>

/*
 * Depth reference plate ("negative") actions.
 *
 * Saving renders a clean Lit frame from the current orbit (no selection
 * outline, no existing plate), records each grid pixel's color and inverse
 * depth, and embeds the capture camera, so the file reopens anywhere without
 * the source OBJ. Opening a malformed file leaves the current plate and scene
 * untouched and reports the failure.
 */
@implementation Viewer (Plate)
- (void)savePlate:(id)sender {
    (void)sender;
    Frame shot={0};
    if (!frame_init(&shot,frame.width,frame.height)) { Alert(self.window,@"Could not capture the plate."); return; }
    render(&shot,&scene,orbit(yaw,pitch,radius,1.6f),BEAUTY,0);
    Plate captured={0};
    if (!plate_capture(&captured,&shot,yaw,pitch,radius)) {
        frame_destroy(&shot);
        plate_destroy(&captured);
        Alert(self.window,@"Could not capture the plate.");
        return;
    }
    frame_destroy(&shot);
    NSSavePanel *panel=[NSSavePanel savePanel];
    panel.nameFieldStringValue=@"reference-plate.dfp";
    panel.allowedContentTypes=@[[UTType typeWithFilenameExtension:@"dfp"] ?: UTTypeData];
    [panel beginSheetModalForWindow:self.window completionHandler:^(NSModalResponse response) {
        if (response!=NSModalResponseOK) { plate_destroy(&captured); return; }
        if (!plate_write(&captured,panel.URL.fileSystemRepresentation)) {
            plate_destroy(&captured);
            Alert(self.window,@"Could not save the plate.");
            return;
        }
        /* The freshly saved negative becomes the active reference. */
        if (self->hasPlate) plate_destroy(&self->plate);
        self->plate=captured;
        self->hasPlate=YES;
        self->solo=NO;
        [self refresh];
    }];
}
- (void)openPlate:(id)sender {
    (void)sender;
    NSOpenPanel *panel=[NSOpenPanel openPanel];
    panel.allowedContentTypes=@[[UTType typeWithFilenameExtension:@"dfp"] ?: UTTypeData];
    [panel beginSheetModalForWindow:self.window completionHandler:^(NSModalResponse response) {
        if (response!=NSModalResponseOK) return;
        Plate loaded={0};
        if (!plate_read(&loaded,panel.URL.fileSystemRepresentation)) {
            /* Failure keeps the current plate and scene. */
            Alert(self.window,@"Could not open the plate. The file is truncated or carries invalid depth or camera parameters.");
            return;
        }
        if (self->hasPlate) plate_destroy(&self->plate);
        self->plate=loaded;
        self->hasPlate=YES;
        self->solo=NO;
        [self refresh];
    }];
}
- (void)closePlate:(id)sender {
    (void)sender;
    if (!hasPlate) return;
    plate_destroy(&plate);
    plate=(Plate){0};
    hasPlate=NO;
    solo=NO;
    [self refresh];
}
- (void)toggleSolo:(id)sender {
    (void)sender;
    if (!hasPlate) return;
    solo=!solo;
    [self refresh];
}
@end
