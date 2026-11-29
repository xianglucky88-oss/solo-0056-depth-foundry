#include "foundry.h"
#include <stdio.h>
#include <stdlib.h>

/* Hard ceiling on pixel buffers plus PNG encoding buffers held at once.  The
   renderer works in horizontal bands, so this bounds the whole export no
   matter how many pixels the full image has. */
#define EXPORT_LIMIT ((size_t)64*1024*1024)
/* Working target, leaving headroom for allocator rounding and the row copies. */
#define TILE_TARGET ((size_t)32*1024*1024)
#define BYTES_PER_PIXEL (3+sizeof(float)+sizeof(uint16_t))

static bool rect_inside(PixelRect region,int width,int height) {
    if (region.width<1 || region.height<1 || region.x<0 || region.y<0) return false;
    if (region.x>width-region.width || region.y>height-region.height) return false;
    return true;
}

bool render_png(const Scene *scene,Camera camera,Mode mode,uint16_t selected,
                int width,int height,PixelRect region,const char *path,size_t *peak_bytes) {
    if (width<1 || height<1 || !rect_inside(region,width,height)) return false;

    /* The tile spans the crop plus a one-pixel apron on every side (clamped to
       the canvas).  Every displayed pixel is a pure function of its own owner
       and its four neighbours, so the apron is what keeps a crop border from
       inventing an outline and keeps a real outline continuous across crops. */
    int x0=region.x>0 ? region.x-1 : 0;
    int x1=region.x+region.width<width ? region.x+region.width+1 : width;
    int tile_width=x1-x0;

    size_t row_bytes=(size_t)region.width*3;
    size_t encoder_bytes=png_writer_footprint(region.width);
    size_t overhead=row_bytes+encoder_bytes;
    if (overhead>=EXPORT_LIMIT) return false;

    size_t tile_row_bytes=(size_t)tile_width*BYTES_PER_PIXEL;
    size_t available=EXPORT_LIMIT-overhead;
    size_t max_rows=available/tile_row_bytes; /* apron rows = 1 above + 1 below */
    if (max_rows<3) return false;
    size_t rows_per_band=TILE_TARGET/tile_row_bytes;
    if (rows_per_band>max_rows) rows_per_band=max_rows;
    if (rows_per_band<3) rows_per_band=3;

    uint8_t *row=malloc(row_bytes);
    if (!row) return false;
    PngWriter *writer=png_writer_open(path,region.width,region.height);
    if (!writer) { free(row); return false; }

    /* Each band keeps one apron row above and below its own rows, so an
       outline on a band seam still sees the neighbouring canvas row. */
    int step=(int)(rows_per_band-2);

    size_t peak=0;
    bool okay=true;
    for (int y=region.y;okay && y<region.y+region.height;y+=step) {
        int rows=region.y+region.height-y;
        if (rows>step) rows=step;
        int y0=y>0 ? y-1 : 0;
        int y1=y+rows<height ? y+rows+1 : height;

        Frame tile;
        if (!frame_init_tile(&tile,width,height,x0,y0,tile_width,y1-y0)) { okay=false; break; }
        size_t total=(size_t)tile_width*(size_t)(y1-y0)*BYTES_PER_PIXEL+overhead;
        if (total>peak) peak=total;

        render(&tile,scene,camera,mode,selected);
        for (int ry=y;okay && ry<y+rows;ry++) {
            const uint8_t *source=tile.rgb+(((size_t)(ry-y0)*tile_width+(size_t)(region.x-x0))*3);
            for (int rx=0;rx<region.width;rx++) {
                row[3*rx]=source[3*rx];
                row[3*rx+1]=source[3*rx+1];
                row[3*rx+2]=source[3*rx+2];
            }
            okay=png_writer_row(writer,row);
        }
        frame_destroy(&tile);
    }

    free(row);
    if (peak_bytes) *peak_bytes=peak;
    if (!okay) { png_writer_abort(writer); remove(path); return false; }
    /* png_writer_finish takes ownership of the writer either way. */
    if (!png_writer_finish(writer)) { remove(path); return false; }
    return true;
}
