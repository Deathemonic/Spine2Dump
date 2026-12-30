#ifndef SPINE2DUMP_RENDER_GPU_RENDERER_H
#define SPINE2DUMP_RENDER_GPU_RENDERER_H

#include "render/gpu/backend.h"
#include "render/slots.h"

int gpu_render(GpuBackend* backend, const RenderInput* request, RgbaImage* out);

#endif
