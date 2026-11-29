#import "Viewer.h"
#include <string.h>

NSImage *FrameImage(const Frame *frame) {
    NSBitmapImageRep *bitmap = [[NSBitmapImageRep alloc] initWithBitmapDataPlanes:NULL pixelsWide:frame->tile_width pixelsHigh:frame->tile_height bitsPerSample:8 samplesPerPixel:3 hasAlpha:NO isPlanar:NO colorSpaceName:NSDeviceRGBColorSpace bytesPerRow:frame->tile_width*3 bitsPerPixel:24];
    memcpy(bitmap.bitmapData, frame->rgb, (size_t)frame->tile_width*frame->tile_height*3);
    NSImage *image=[[NSImage alloc] initWithSize:NSMakeSize(frame->tile_width, frame->tile_height)];
    [image addRepresentation:bitmap];
    return image;
}
