#ifndef SPINE2DUMP_RENDER_GPU_BACKEND_H
#define SPINE2DUMP_RENDER_GPU_BACKEND_H

#include "assets/atlas.h"
#include "render/canvas.h"
#include "render/triangle.h"

typedef struct GpuBackend GpuBackend;

GpuBackend* gpu_backend_init(int width, int height);
int gpu_backend_upload_atlas(GpuBackend* backend, const AtlasPages* pages);
void gpu_backend_begin_frame(GpuBackend* backend);
int gpu_draw(GpuBackend* backend, const DrawTriangle* triangle);
int gpu_backend_end_frame(GpuBackend* backend, RgbaImage* out);
void gpu_backend_shutdown(GpuBackend* backend);

#endif
