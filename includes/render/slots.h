#ifndef SPINE2DUMP_RENDER_SLOTS_H
#define SPINE2DUMP_RENDER_SLOTS_H

#include "assets/atlas.h"
#include "render/triangle.h"
#include "shared/types.h"
#include "spine/compat.h"

typedef int (*TriangleSink)(const DrawTriangle* triangle, void* user);

typedef struct RenderInput {
    SpineSkeleton* skeleton;
    const AtlasPages* pages;
    const RenderOptions* options;
} RenderInput;

int walk_slots(const RenderInput* request, TriangleSink sink, void* user);

#endif
