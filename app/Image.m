#import "Viewer.h"
#include <string.h>

NSImage *FrameImage(const Frame *frame) {
    NSBitmapImageRep *bitmap = [[NSBitmapImageRep alloc] initWithBitmapDataPlanes:NULL pixelsWide:frame->width pixelsHigh:frame->height bitsPerSample:8 samplesPerPixel:3 hasAlpha:NO isPlanar:NO colorSpaceName:NSDeviceRGBColorSpace bytesPerRow:frame->width*3 bitsPerPixel:24];
    memcpy(bitmap.bitmapData, frame->rgb, (size_t)frame->width*frame->height*3);
    NSImage *image=[[NSImage alloc] initWithSize:NSMakeSize(frame->width,frame->height)];
    [image addRepresentation:bitmap];
    return image;
}
