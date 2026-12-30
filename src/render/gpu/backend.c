#include "render/gpu/backend.h"

#include <stdlib.h>
#include <string.h>

#include <sokol_gfx.h>

#include "render/gpu/context.h"
#include "render/gpu/frame.h"
#include "render/gpu/pipeline.h"

struct GpuBackend {
    GlContext* gl;
    int width;
    int height;
    sg_image color;
    sg_view color_view;
    sg_attachments attachments;
    sg_buffer vertex_buffer;
    int gpu_vertex_capacity;
    GpuPipelines pipelines;
    sg_image* images;
    sg_view* image_views;
    int image_count;
    GpuFrame frame;
};

static int flip_rows(RgbaImage* image) {
    size_t stride = (size_t)image->width * 4;
    unsigned char* temp = malloc(stride);
    if (temp == NULL) {
        return -1;
    }

    for (int y = 0; y < image->height / 2; y++) {
        unsigned char* top = image->pixels + (size_t)y * stride;
        unsigned char* bottom = image->pixels + (size_t)(image->height - 1 - y) * stride;
        memcpy(temp, top, stride);
        memcpy(top, bottom, stride);
        memcpy(bottom, temp, stride);
    }

    free(temp);
    return 0;
}

GpuBackend* gpu_backend_init(int width, int height) {
    if (width <= 0 || height <= 0) {
        return NULL;
    }
    GlContext* gl = gl_context_create();
    if (gl == NULL) {
        return NULL;
    }

    sg_setup(&(sg_desc){
        .environment =
            {
                .defaults =
                    {
                        .color_format = SG_PIXELFORMAT_RGBA8,
                        .depth_format = SG_PIXELFORMAT_NONE,
                        .sample_count = 1,
                    },
            },
    });
    if (!sg_isvalid()) {
        gl_context_destroy(gl);
        return NULL;
    }

    GpuBackend* backend = calloc(1, sizeof(*backend));
    if (backend == NULL) {
        sg_shutdown();
        gl_context_destroy(gl);
        return NULL;
    }
    backend->gl = gl;
    backend->width = width;
    backend->height = height;
    backend->color = sg_make_image(&(sg_image_desc){
        .usage = {.color_attachment = true},
        .width = width,
        .height = height,
        .pixel_format = SG_PIXELFORMAT_RGBA8,
        .sample_count = 1,
    });
    backend->color_view = sg_make_view(&(sg_view_desc){
        .color_attachment = {.image = backend->color},
    });
    backend->attachments = (sg_attachments){
        .colors[0] = backend->color_view,
    };
    if (sg_query_image_state(backend->color) != SG_RESOURCESTATE_VALID ||
        sg_query_view_state(backend->color_view) != SG_RESOURCESTATE_VALID ||
        gpu_pipeline_init(&backend->pipelines) != 0) {
        gpu_backend_shutdown(backend);
        return NULL;
    }
    return backend;
}

int gpu_backend_upload_atlas(GpuBackend* backend, const AtlasPages* pages) {
    if (backend == NULL || pages == NULL) {
        return -1;
    }
    backend->images = calloc((size_t)pages->count, sizeof(*backend->images));
    backend->image_views = calloc((size_t)pages->count, sizeof(*backend->image_views));
    if ((backend->images == NULL || backend->image_views == NULL) && pages->count > 0) {
        return -1;
    }
    backend->image_count = pages->count;
    for (int i = 0; i < pages->count; i++) {
        const RgbaImage* page = &pages->items[i].image;
        backend->images[i] = sg_make_image(&(sg_image_desc){
            .width = page->width,
            .height = page->height,
            .pixel_format = SG_PIXELFORMAT_RGBA8,
            .data = {.mip_levels[0] = {.ptr = page->pixels,
                                       .size = (size_t)page->width * (size_t)page->height *
                                               (size_t)4}},
        });
        backend->image_views[i] = sg_make_view(&(sg_view_desc){
            .texture = {.image = backend->images[i]},
        });
        if (sg_query_image_state(backend->images[i]) != SG_RESOURCESTATE_VALID ||
            sg_query_view_state(backend->image_views[i]) != SG_RESOURCESTATE_VALID) {
            return -1;
        }
    }
    return 0;
}

void gpu_backend_begin_frame(GpuBackend* backend) {
    if (backend == NULL) {
        return;
    }
    gpu_frame_reset(&backend->frame);
    backend->frame.width = backend->width;
    backend->frame.height = backend->height;
}

int gpu_draw(GpuBackend* backend, const DrawTriangle* triangle) {
    if (!backend || !triangle || triangle->page_index < 0 ||
        triangle->page_index >= backend->image_count) {
        return -1;
    }

    return gpu_frame_push(&backend->frame, triangle);
}

int gpu_backend_end_frame(GpuBackend* backend, RgbaImage* out) {
    if (backend == NULL || out == NULL) {
        return -1;
    }

    sg_begin_pass(&(sg_pass){
        .attachments = {.colors[0] = backend->color_view},
        .action = {.colors[0] = {.load_action = SG_LOADACTION_CLEAR,
                                 .clear_value = {0.0f, 0.0f, 0.0f, 0.0f}}},
    });

    int submit_result = gpu_frame_submit(&(GpuFrameSubmitRequest){
        .frame = &backend->frame,
        .vertex_buffer = &backend->vertex_buffer,
        .gpu_vertex_capacity = &backend->gpu_vertex_capacity,
        .image_views = backend->image_views,
        .pipelines = &backend->pipelines,
    });

    sg_end_pass();
    sg_commit();

    if (submit_result != 0) {
        return -1;
    }

    RgbaImage image = {
        .pixels = calloc((size_t)backend->width * (size_t)backend->height * 4, 1),
        .width = backend->width,
        .height = backend->height,
    };

    if (image.pixels == NULL) {
        return -1;
    }

    sg_gl_image_info info = sg_gl_query_image_info(backend->color);
    int result = gl_context_read_rgba(info.tex[info.active_slot], info.tex_target, &image);
    sg_reset_state_cache();

    if (result != 0 || flip_rows(&image) != 0) {
        rgba_image_free(&image);
        return -1;
    }

    *out = image;
    return 0;
}

void gpu_backend_shutdown(GpuBackend* backend) {
    if (backend == NULL) {
        return;
    }

    for (int i = 0; i < backend->image_count; i++) {
        sg_destroy_view(backend->image_views[i]);
        sg_destroy_image(backend->images[i]);
    }

    free(backend->image_views);
    free(backend->images);

    gpu_frame_dispose(&backend->frame);
    gpu_pipeline_dispose(&backend->pipelines);

    sg_destroy_buffer(backend->vertex_buffer);
    sg_destroy_view(backend->color_view);
    sg_destroy_image(backend->color);
    sg_shutdown();

    gl_context_destroy(backend->gl);

    free(backend);
}
