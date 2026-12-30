#ifndef SPINE2DUMP_OUTPUT_PNG_H
#define SPINE2DUMP_OUTPUT_PNG_H

#include "render/canvas.h"

typedef struct {
    const RgbaImage* image;
    const RenderOptions* options;
    const RenderCropRect* forced_crop;
    const char* output_path;
} PngOutput;

int png_read(const char* filename, RgbaImage* out);
int png_write(const PngOutput* request);

#endif
