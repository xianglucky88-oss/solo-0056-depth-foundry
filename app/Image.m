#import "Viewer.h"
#include <string.h>

NSImage *FrameImage(const Frame *frame) {
    NSBitmapImageRep *bitmap = [[NSBitmapImageRep alloc] initWithBitmapDataPlanes:NULL pixelsWide:frame->width pixelsHigh:frame->height bitsPerSample:8 samplesPerPixel:3 hasAlpha:NO isPlanar:NO colorSpaceName:NSDeviceRGBColorSpace bytesPerRow:frame->width*3 bitsPerPixel:24];
    memcpy(bitmap.bitmapData, frame->rgb, (size_t)frame->width*frame->height*3);
    NSImage *image=[[NSImage alloc] initWithSize:NSMakeSize(frame->width,frame->height)];
    [image addRepresentation:bitmap];
    return image;
}

/* Standalone plate image: pixels owned by the plate are opaque, empty pixels
   stay fully transparent, and it is shown at its native capture pixel size. */
NSImage *SoloImage(const Frame *frame) {
    NSBitmapImageRep *bitmap = [[NSBitmapImageRep alloc] initWithBitmapDataPlanes:NULL pixelsWide:frame->width pixelsHigh:frame->height bitsPerSample:8 samplesPerPixel:4 hasAlpha:YES isPlanar:NO colorSpaceName:NSDeviceRGBColorSpace bytesPerRow:frame->width*4 bitsPerPixel:32];
    uint8_t *out=bitmap.bitmapData;
    size_t count=(size_t)frame->width*frame->height;
    for (size_t i=0;i<count;i++) {
        bool filled=frame->owner[i]==PLATE_OWNER_SOLO;
        out[4*i]=frame->rgb[3*i];
        out[4*i+1]=frame->rgb[3*i+1];
        out[4*i+2]=frame->rgb[3*i+2];
        out[4*i+3]=filled ? 255 : 0;
    }
    NSImage *image=[[NSImage alloc] initWithSize:NSMakeSize(frame->width,frame->height)];
    [image addRepresentation:bitmap];
    return image;
}
