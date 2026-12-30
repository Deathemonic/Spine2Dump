#ifndef SPINE2DUMP_RENDER_GPU_FRAME_H
#define SPINE2DUMP_RENDER_GPU_FRAME_H

#include <stdint.h>

#include <sokol_gfx.h>

#include "render/gpu/pipeline.h"
#include "render/triangle.h"

typedef struct GpuVertex {
    float x;
    float y;
    float u;
    float v;
    uint32_t color;
} GpuVertex;

typedef struct GpuBatch {
    int page_index;
    int blend_mode;
    int base_vertex;
    int vertex_count;
} GpuBatch;

typedef struct GpuFrame {
    int width;
    int height;
    GpuVertex* vertices;
    int vertex_count;
    int vertex_capacity;
    GpuBatch* batches;
    int batch_count;
    int batch_capacity;
} GpuFrame;

typedef struct GpuFrameSubmitRequest {
    GpuFrame* frame;
    sg_buffer* vertex_buffer;
    int* gpu_vertex_capacity;
    sg_view* image_views;
    const GpuPipelines* pipelines;
} GpuFrameSubmitRequest;

void gpu_frame_reset(GpuFrame* frame);
void gpu_frame_dispose(GpuFrame* frame);
int gpu_frame_push(GpuFrame* frame, const DrawTriangle* request);
int gpu_frame_submit(const GpuFrameSubmitRequest* request);

#endif
