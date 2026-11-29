#import "Viewer.h"
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>

@interface ExportSheet : NSWindowController
@property (strong) NSTextField *widthField;
@property (strong) NSTextField *heightField;
@property (strong) NSButton *cropCheckbox;
@property (strong) NSTextField *xField;
@property (strong) NSTextField *yField;
@property (strong) NSTextField *cropWidthField;
@property (strong) NSTextField *cropHeightField;
@property (strong) NSTextField *message;
@property (strong) NSButton *saveButton;
@property NSInteger width, height;
@property BOOL cropping;
@property NSInteger cropX, cropY, cropWidth, cropHeight;
@property BOOL confirmed;
@end

@implementation ExportSheet

- (instancetype)initWithWidth:(NSInteger)width height:(NSInteger)height {
    NSWindow *window=[[NSWindow alloc] initWithContentRect:NSMakeRect(0,0,380,360)
                                                 styleMask:NSWindowStyleMaskTitled
                                                   backing:NSBackingStoreBuffered
                                                     defer:NO];
    window.title=@"Export PNG";
    if (!(self=[super initWithWindow:window])) return nil;

    self.widthField=[NSTextField textFieldWithString:[NSString stringWithFormat:@"%ld",(long)width]];
    self.heightField=[NSTextField textFieldWithString:[NSString stringWithFormat:@"%ld",(long)height]];
    self.xField=[NSTextField textFieldWithString:@"0"];
    self.yField=[NSTextField textFieldWithString:@"0"];
    self.cropWidthField=[NSTextField textFieldWithString:[NSString stringWithFormat:@"%ld",(long)width]];
    self.cropHeightField=[NSTextField textFieldWithString:[NSString stringWithFormat:@"%ld",(long)height]];
    self.cropCheckbox=[NSButton checkboxWithTitle:@"Export a region" target:self action:@selector(cropToggled:)];
    self.message=[NSTextField labelWithString:@"Full-image pixels, top-left origin. Region coordinates are pixels in that full image."];
    self.message.textColor=[NSColor secondaryLabelColor];
    self.message.font=[NSFont systemFontOfSize:11];

    NSGridView *grid=[NSGridView gridViewWithViews:@[
        @[[NSTextField labelWithString:@"Full width"], self.widthField],
        @[[NSTextField labelWithString:@"Full height"], self.heightField],
        @[self.cropCheckbox],
        @[[NSTextField labelWithString:@"Region x"], self.xField],
        @[[NSTextField labelWithString:@"Region y"], self.yField],
        @[[NSTextField labelWithString:@"Region width"], self.cropWidthField],
        @[[NSTextField labelWithString:@"Region height"], self.cropHeightField],
    ]];
    grid.rowSpacing=6;
    grid.columnSpacing=10;
    grid.frame=NSMakeRect(20,96,340,240);
    [window.contentView addSubview:grid];
    self.message.frame=NSMakeRect(20,44,340,44);
    [window.contentView addSubview:self.message];

    self.saveButton=[NSButton buttonWithTitle:@"Save…" target:self action:@selector(save:)];
    self.saveButton.keyEquivalent=@"\r";
    NSButton *cancel=[NSButton buttonWithTitle:@"Cancel" target:self action:@selector(cancel:)];
    cancel.keyEquivalent=@"\e";
    NSStackView *buttons=[NSStackView stackViewWithViews:@[cancel,self.saveButton]];
    buttons.orientation=NSUserInterfaceLayoutOrientationHorizontal;
    buttons.frame=NSMakeRect(210,12,150,28);
    [window.contentView addSubview:buttons];

    self.width=width; self.height=height;
    [self cropToggled:self.cropCheckbox];
    return self;
}

- (void)cropToggled:(id)sender {
    (void)sender;
    BOOL on=self.cropCheckbox.state==NSControlStateValueOn;
    for (NSTextField *field in @[self.xField,self.yField,self.cropWidthField,self.cropHeightField]) field.enabled=on;
}

static BOOL ReadInteger(NSTextField *field,NSInteger *out) {
    NSScanner *scanner=[NSScanner scannerWithString:field.stringValue];
    long long value=0;
    if (![scanner scanLongLong:&value] || ![scanner isAtEnd]) return NO;
    if (value<-2147483647LL || value>2147483647LL) return NO;
    *out=(NSInteger)value;
    return YES;
}

- (void)save:(id)sender {
    (void)sender;
    NSInteger width=0, height=0, x=0, y=0, w=0, h=0;
    if (!ReadInteger(self.widthField,&width) || !ReadInteger(self.heightField,&height) || width<1 || height<1) {
        self.message.stringValue=@"Full-image width and height must be positive whole numbers.";
        return;
    }
    if (self.cropCheckbox.state==NSControlStateValueOn) {
        if (!ReadInteger(self.xField,&x) || !ReadInteger(self.yField,&y) || !ReadInteger(self.cropWidthField,&w) || !ReadInteger(self.cropHeightField,&h)) {
            self.message.stringValue=@"Region values must be whole numbers.";
            return;
        }
        if (w<1 || h<1 || x<0 || y<0 || x>width-w || y>height-h) {
            self.message.stringValue=@"The region must be a positive rectangle entirely inside the full image.";
            return;
        }
    }
    self.width=width; self.height=height;
    self.cropping=self.cropCheckbox.state==NSControlStateValueOn;
    self.cropX=x; self.cropY=y; self.cropWidth=w; self.cropHeight=h;
    self.confirmed=YES;
    [self.window.sheetParent endSheet:self.window returnCode:NSModalResponseOK];
}

- (void)cancel:(id)sender {
    (void)sender;
    self.confirmed=NO;
    [self.window.sheetParent endSheet:self.window returnCode:NSModalResponseCancel];
}
@end
@implementation Viewer (Files)

- (void)exportImage:(id)sender {
    (void)sender;
    /* The camera, render mode and selection are read as they are now and the
       export re-renders at the requested size; the window frame is never
       resized, re-rendered or replaced, so orbiting and picking keep working. */
    ExportSheet *sheet=[[ExportSheet alloc] initWithWidth:self->frame.width height:self->frame.height];
    [self.window beginSheet:sheet.window completionHandler:^(NSModalResponse response) {
        (void)response;
        if (!sheet.confirmed) return;
        NSSavePanel *panel=[NSSavePanel savePanel];
        panel.nameFieldStringValue=sheet.cropping ? @"depth-foundry-crop.png" : @"depth-foundry.png";
        panel.allowedContentTypes=@[UTTypePNG];
        [panel beginSheetModalForWindow:self.window completionHandler:^(NSModalResponse saveResponse) {
            if (saveResponse!=NSModalResponseOK) return;
            PixelRect region=sheet.cropping
                ? (PixelRect){(int)sheet.cropX,(int)sheet.cropY,(int)sheet.cropWidth,(int)sheet.cropHeight}
                : (PixelRect){0,0,(int)sheet.width,(int)sheet.height};
            BOOL okay=render_png(&self->scene,[self currentCamera],self->mode,self->selection,
                                 (int)sheet.width,(int)sheet.height,region,panel.URL.fileSystemRepresentation,NULL);
            if (!okay) Alert(self.window,@"Could not save the PNG. Use positive dimensions, keep the region inside the full image, and try again.");
        }];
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
@end
