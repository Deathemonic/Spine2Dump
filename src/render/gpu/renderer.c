#include "render/gpu/renderer.h"

#include <stddef.h>

static int gpu_sink(const DrawTriangle* triangle, void* user) {
    return gpu_draw(user, triangle);
}

int gpu_render(GpuBackend* backend, const RenderInput* request, RgbaImage* out) {
    if (!backend || !out) {
        return -1;
    }

    gpu_backend_begin_frame(backend);
    if (walk_slots(request, gpu_sink, backend) != 0) {
        return -1;
    }

    return gpu_backend_end_frame(backend, out);
}
