#ifndef SPINE2DUMP_RENDER_GPU_PIPELINE_H
#define SPINE2DUMP_RENDER_GPU_PIPELINE_H

#include <sokol_gfx.h>

#include "render/triangle.h"

typedef struct GpuPipelines {
    sg_shader shader;
    sg_pipeline pipelines[BLEND_COUNT];
    sg_sampler sampler;
} GpuPipelines;

int gpu_pipeline_init(GpuPipelines* pipelines);
void gpu_pipeline_dispose(GpuPipelines* pipelines);

#endif
