#ifndef SPINE2DUMP_RENDER_CPU_RASTER_H
#define SPINE2DUMP_RENDER_CPU_RASTER_H

#include "render/canvas.h"
#include "render/triangle.h"

typedef struct RasterTexture {
    const unsigned char* pixels;
    int width;
    int height;
} RasterTexture;

void raster_draw(RgbaImage* target, const RasterTexture* texture, const DrawTriangle* request);

#endif
