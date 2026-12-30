#include "render/cpu/renderer.h"

#include <stdint.h>
#include <stdlib.h>

#include "render/cpu/raster.h"

typedef struct {
    RgbaImage* canvas;
    const AtlasPage* pages;
} CpuSinkContext;

static int cpu_sink(const DrawTriangle* triangle, void* user) {
    CpuSinkContext* context = user;
    const RgbaImage* page = &context->pages[triangle->page_index].image;
    RasterTexture texture = {page->pixels, page->width, page->height};
    raster_draw(context->canvas, &texture, triangle);
    return 0;
}

int cpu_render(const RenderInput* request, RgbaImage* out) {
    if (request == NULL || request->skeleton == NULL || request->pages == NULL ||
        request->options == NULL || out == NULL) {
        return -1;
    }

    int width = request->options->width;
    int height = request->options->height;

    if (width <= 0 || height <= 0 || request->options->scale <= 0.0f ||
        (size_t)width > SIZE_MAX / 4 / (size_t)height) {
        return -1;
    }

    RgbaImage canvas = {
        .pixels = calloc((size_t)width * (size_t)height * 4, 1),
        .width = width,
        .height = height,
    };

    if (canvas.pixels == NULL) {
        return -1;
    }

    CpuSinkContext context = {
        .canvas = &canvas,
        .pages = request->pages->items,
    };

    if (walk_slots(request, cpu_sink, &context) != 0) {
        rgba_image_free(&canvas);
        return -1;
    }

    *out = canvas;
    return 0;
}
