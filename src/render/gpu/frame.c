#include "render/gpu/frame.h"

#include <limits.h>
#include <stdint.h>
#include <stdlib.h>

#include <sokol_gfx.h>

enum {
    GPU_INITIAL_VERTICES = 65536,
    GPU_INITIAL_BATCHES = 256,
};

static uint32_t pack_color(const float values[4]) {
    uint32_t result = 0;
    for (int i = 0; i < 4; i++) {
        float scaled = values[i] * 255.0f;
        if (scaled < 0.0f) {
            scaled = 0.0f;
        }
        if (scaled > 255.0f) {
            scaled = 255.0f;
        }
        result |= (uint32_t)(unsigned char)scaled << (i * 8);
    }
    return result;
}

static int next_capacity(int current, int needed, size_t item_size) {
    while (current < needed) {
        if (current > INT_MAX / 2) {
            return -1;
        }

        current *= 2;
    }

    return (size_t)current <= SIZE_MAX / item_size ? current : -1;
}

static int ensure_vertex_capacity(GpuFrame* frame, int needed) {
    if (needed <= frame->vertex_capacity) {
        return 0;
    }

    int initial = frame->vertex_capacity ? frame->vertex_capacity : GPU_INITIAL_VERTICES;
    int capacity = next_capacity(initial, needed, sizeof(GpuVertex));

    if (capacity < 0) {
        return -1;
    }

    GpuVertex* vertices = realloc(frame->vertices, (size_t)capacity * sizeof(*vertices));

    if (vertices == NULL) {
        return -1;
    }

    frame->vertices = vertices;
    frame->vertex_capacity = capacity;

    return 0;
}

static int ensure_batch_capacity(GpuFrame* frame, int needed) {
    if (needed <= frame->batch_capacity) {
        return 0;
    }

    int initial = frame->batch_capacity ? frame->batch_capacity : GPU_INITIAL_BATCHES;
    int capacity = next_capacity(initial, needed, sizeof(GpuBatch));

    if (capacity < 0) {
        return -1;
    }

    GpuBatch* batches = realloc(frame->batches, (size_t)capacity * sizeof(*batches));

    if (batches == NULL) {
        return -1;
    }

    frame->batches = batches;
    frame->batch_capacity = capacity;

    return 0;
}

static int ensure_gpu_capacity(sg_buffer* vertex_buffer, int* gpu_vertex_capacity, int needed) {
    if (needed <= *gpu_vertex_capacity && vertex_buffer->id != SG_INVALID_ID) {
        return 0;
    }

    int initial = *gpu_vertex_capacity ? *gpu_vertex_capacity : GPU_INITIAL_VERTICES;
    int capacity = next_capacity(initial, needed, sizeof(GpuVertex));

    if (capacity < 0) {
        return -1;
    }

    if (vertex_buffer->id != SG_INVALID_ID) {
        sg_destroy_buffer(*vertex_buffer);
    }
    *vertex_buffer = sg_make_buffer(&(sg_buffer_desc){
        .size = (size_t)capacity * sizeof(GpuVertex),
        .usage = {.dynamic_update = true},
    });

    if (sg_query_buffer_state(*vertex_buffer) != SG_RESOURCESTATE_VALID) {
        return -1;
    }

    *gpu_vertex_capacity = capacity;

    return 0;
}

void gpu_frame_reset(GpuFrame* frame) {
    if (frame == NULL) {
        return;
    }

    frame->vertex_count = 0;
    frame->batch_count = 0;
}

void gpu_frame_dispose(GpuFrame* frame) {
    if (frame == NULL) {
        return;
    }

    free(frame->batches);
    free(frame->vertices);

    *frame = (GpuFrame){};
}

int gpu_frame_push(GpuFrame* frame, const DrawTriangle* request) {
    if (!frame || !request || frame->width <= 0 || frame->height <= 0) {
        return -1;
    }

    if (frame->vertex_count > INT_MAX - 3 || frame->batch_count == INT_MAX ||
        ensure_vertex_capacity(frame, frame->vertex_count + 3) != 0) {
        return -1;
    }

    int blend_mode = request->shade.blend_mode;
    if (blend_mode < 0 || blend_mode >= BLEND_COUNT) {
        blend_mode = BLEND_NORMAL;
    }

    if (frame->batch_count == 0 ||
        frame->batches[frame->batch_count - 1].page_index != request->page_index ||
        frame->batches[frame->batch_count - 1].blend_mode != blend_mode) {
        if (ensure_batch_capacity(frame, frame->batch_count + 1) != 0) {
            return -1;
        }

        frame->batches[frame->batch_count] = (GpuBatch){
            .page_index = request->page_index,
            .blend_mode = blend_mode,
            .base_vertex = frame->vertex_count,
            .vertex_count = 0,
        };
        frame->batch_count++;
    }

    int indices[3] = {request->triangle.a, request->triangle.b, request->triangle.c};
    uint32_t color = pack_color(request->shade.color);

    for (int i = 0; i < 3; i++) {
        int index = indices[i];

        float world_x = request->vertices[index * 2];
        float world_y = request->vertices[index * 2 + 1];

        GpuVertex* out = &frame->vertices[frame->vertex_count++];

        out->x = (world_x - request->transform.min_x) * request->transform.scale /
                 (float)frame->width;
        out->y = ((float)(frame->height - 1) -
                  (world_y - request->transform.min_y) * request->transform.scale) /
                 (float)frame->height;
        out->u = request->uvs[index * 2];
        out->v = request->uvs[index * 2 + 1];
        out->color = color;
    }

    frame->batches[frame->batch_count - 1].vertex_count += 3;

    return 0;
}

int gpu_frame_submit(const GpuFrameSubmitRequest* request) {
    if (request == NULL || request->frame == NULL || request->vertex_buffer == NULL ||
        request->gpu_vertex_capacity == NULL || request->image_views == NULL ||
        request->pipelines == NULL) {
        return -1;
    }

    GpuFrame* frame = request->frame;

    if (frame->vertex_count > 0 &&
        ensure_gpu_capacity(request->vertex_buffer, request->gpu_vertex_capacity,
                            frame->vertex_count) != 0) {
        return -1;
    }

    if (frame->vertex_count > 0) {
        sg_update_buffer(*request->vertex_buffer,
                         &(sg_range){
                             .ptr = frame->vertices,
                             .size = (size_t)frame->vertex_count * sizeof(*frame->vertices),
                         });
    }

    for (int i = 0; i < frame->batch_count; i++) {
        GpuBatch* batch = &frame->batches[i];

        sg_apply_pipeline(request->pipelines->pipelines[batch->blend_mode]);
        sg_apply_bindings(&(sg_bindings){
            .vertex_buffers[0] = *request->vertex_buffer,
            .views[0] = request->image_views[batch->page_index],
            .samplers[0] = request->pipelines->sampler,
        });

        sg_draw(batch->base_vertex, batch->vertex_count, 1);
    }

    return 0;
}
