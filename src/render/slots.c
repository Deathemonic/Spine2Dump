#include "render/slots.h"

#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#if !RUNTIME_AT_LEAST(4, 3)
    #include <spine/Attachment.h>
    #include <spine/MeshAttachment.h>
    #include <spine/RegionAttachment.h>
    #include <spine/SkeletonClipping.h>
    #include <spine/SlotData.h>
    #include <spine/VertexAttachment.h>
#endif
#include <zf_log/zf_log.h>

#include "spine/compat.h"

#if !RUNTIME_AT_LEAST(4, 3)
static RasterShade slot_shade(const SpineSkeleton* skeleton, const spSlot* slot) {
    const SpineAttachment* attachment = slot->attachment;
    const spColor* tint = attachment->type == SP_ATTACHMENT_REGION
                              ? &((const spRegionAttachment*)attachment)->color
                              : &((const spMeshAttachment*)attachment)->color;
    int blend = BLEND_NORMAL;

    switch (slot->data->blendMode) {
        case SP_BLEND_MODE_ADDITIVE:
            blend = BLEND_ADDITIVE;
            break;
        case SP_BLEND_MODE_MULTIPLY:
            blend = BLEND_MULTIPLY;
            break;
        case SP_BLEND_MODE_SCREEN:
            blend = BLEND_SCREEN;
            break;
        default:
            break;
    }

    return (RasterShade){
        .blend_mode = blend,
        .color =
            {
                skeleton->color.r * slot->color.r * tint->r,
                skeleton->color.g * slot->color.g * tint->g,
                skeleton->color.b * slot->color.b * tint->b,
                skeleton->color.a * slot->color.a * tint->a,
            },
    };
}

static int page_index_for(const AtlasPages* pages, const char* name) {
    for (int i = 0; i < pages->count; i++) {
        if (strcmp(pages->items[i].name, name) == 0) {
            return i;
        }
    }

    return -1;
}

#endif

static int pattern_matches(const char* pattern, const char* text) {
    const char* star = NULL;
    const char* retry = NULL;

    if (pattern == NULL || text == NULL) {
        return 0;
    }

    while (*text != '\0') {
        if (*pattern == *text) {
            pattern++;
            text++;
        } else if (*pattern == '*') {
            star = pattern++;
            retry = text;
        } else if (star != NULL) {
            pattern = star + 1;
            text = ++retry;
        } else {
            return 0;
        }
    }

    while (*pattern == '*') {
        pattern++;
    }

    return *pattern == '\0';
}

static int hidden(const RenderOptions* options,
                  const char* slot_name,
                  const char* attachment_name) {
    for (int i = 0; i < options->hide_count; i++) {
        const char* pattern = options->hide_patterns[i];

        if (pattern_matches(pattern, slot_name) || pattern_matches(pattern, attachment_name)) {
            return 1;
        }
    }

    return 0;
}

#if RUNTIME_AT_LEAST(4, 3)
static int draw_commands(spine_render_command first,
                         const RenderInput* request,
                         TriangleSink sink,
                         void* user) {
    if (!first) {
        ZF_LOGE("No region or mesh attachments to render.");
        return -1;
    }

    float min_x = INFINITY, min_y = INFINITY;
    float max_x = -INFINITY, max_y = -INFINITY;

    for (spine_render_command cmd = first; cmd; cmd = spine_render_command_get_next(cmd)) {
        const float* vertices = spine_render_command_get_positions(cmd);
        int count = spine_render_command_get_num_vertices(cmd);

        for (int i = 0; i < count; i++) {
            min_x = fminf(min_x, vertices[2 * i]);
            min_y = fminf(min_y, vertices[2 * i + 1]);
            max_x = fmaxf(max_x, vertices[2 * i]);
            max_y = fmaxf(max_y, vertices[2 * i + 1]);
        }
    }

    const RenderOptions* options = request->options;
    float scale = options->scale * fminf(((float)options->width - 8.0f) / (max_x - min_x),
                                         ((float)options->height - 8.0f) / (max_y - min_y));

    if (!isfinite(scale) || scale <= 0) {
        return -1;
    }

    for (spine_render_command cmd = first; cmd; cmd = spine_render_command_get_next(cmd)) {
        // The default spine-c texture loader stores the zero-based atlas page index.
        intptr_t page = (intptr_t)spine_render_command_get_texture(cmd);
        if (page < 0 || page >= request->pages->count) {
            return -1;
        }

        const uint16_t* indices = spine_render_command_get_indices(cmd);
        const uint32_t* colors = spine_render_command_get_colors(cmd);

        DrawTriangle draw = {
            .page_index = (int)page,
            .vertices = spine_render_command_get_positions(cmd),
            .uvs = spine_render_command_get_uvs(cmd),
            .transform = {min_x - 4.0f / scale, min_y - 4.0f / scale, scale},
            .shade.blend_mode = (int)spine_render_command_get_blend_mode(cmd),
        };

        int count = spine_render_command_get_num_indices(cmd);

        for (int i = 0; i <= count - 3; i += 3) {
            draw.triangle = (RasterTriangle){indices[i], indices[i + 1], indices[i + 2]};
            uint32_t argb = colors[indices[i]];
            draw.shade.color[0] = (float)((argb >> 16) & 255u) / 255.0f;
            draw.shade.color[1] = (float)((argb >> 8) & 255u) / 255.0f;
            draw.shade.color[2] = (float)(argb & 255u) / 255.0f;
            draw.shade.color[3] = (float)(argb >> 24) / 255.0f;

            if (sink(&draw, user) != 0) {
                return -1;
            }
        }
    }
    return 0;
}

int walk_slots(const RenderInput* request, TriangleSink sink, void* user) {
    SpineSkeleton* skeleton = request->skeleton;
    spine_compat_skeleton_update_world_transform(skeleton);

    if (request->options->hide_count) {
        spine_array_slot slots = spine_skeleton_get_slots(skeleton);
        for (size_t i = 0; i < spine_array_slot_size(slots); i++) {
            spine_slot slot = spine_array_slot_buffer(slots)[i];
            spine_slot_pose pose = spine_slot_get_applied_pose(slot);
            spine_attachment attachment = spine_slot_pose_get_attachment(pose);

            if (attachment &&
                hidden(request->options, spine_slot_data_get_name(spine_slot_get_data(slot)),
                       spine_attachment_get_name(attachment))) {
                spine_slot_pose_set_attachment(pose, nullptr);
            }
        }
    }

    spine_skeleton_renderer renderer = spine_skeleton_renderer_create();
    spine_render_command commands = spine_skeleton_renderer_render(renderer, skeleton);

    int result = draw_commands(commands, request, sink, user);

    spine_skeleton_renderer_dispose(renderer);

    return result;
}
#else
int walk_slots(const RenderInput* request, TriangleSink sink, void* user) {
    if (request == NULL || request->skeleton == NULL || request->pages == NULL ||
        request->options == NULL || sink == NULL) {
        return -1;
    }

    int result = 0;

    SpineSkeleton* skeleton = request->skeleton;

    const AtlasPages* pages = request->pages;

    int width = request->options->width;
    int height = request->options->height;

    if (width <= 0 || height <= 0 || request->options->scale <= 0.0f) {
        return -1;
    }

    spine_compat_skeleton_update_world_transform(skeleton);

    float min_x = 0.0f;
    float min_y = 0.0f;
    float max_x = 1.0f;
    float max_y = 1.0f;

    int has_bounds = 0;

    for (int i = 0; i < skeleton->slotsCount; i++) {
        spSlot* slot = skeleton->drawOrder[i];
        SpineAttachment* attachment = slot->attachment;

        if (attachment == NULL ||
            (attachment->type != SP_ATTACHMENT_REGION && attachment->type != SP_ATTACHMENT_MESH) ||
            hidden(request->options, slot->data->name, attachment->name)) {
            continue;
        }

        int vertex_count = 4;
        float stack_vertices[8];
        float* vertices = stack_vertices;

        if (attachment->type == SP_ATTACHMENT_REGION) {
            spine_compat_region_compute_world_vertices((spRegionAttachment*)attachment, slot,
                                                       vertices, 0, 2);
        } else {
            spMeshAttachment* mesh = (spMeshAttachment*)attachment;
            vertex_count = mesh->super.worldVerticesLength / 2;
            vertices = malloc((size_t)mesh->super.worldVerticesLength * sizeof(float));

            if (vertices == NULL) {
                continue;
            }

            spVertexAttachment_computeWorldVertices(&mesh->super, slot, 0,
                                                    mesh->super.worldVerticesLength, vertices, 0,
                                                    2);
        }

        for (int j = 0; j < vertex_count; j++) {
            float x = vertices[j * 2];
            float y = vertices[j * 2 + 1];

            if (!has_bounds) {
                min_x = max_x = x;
                min_y = max_y = y;
                has_bounds = 1;
            } else {
                min_x = fminf(min_x, x);
                min_y = fminf(min_y, y);
                max_x = fmaxf(max_x, x);
                max_y = fmaxf(max_y, y);
            }
        }

        if (vertices != stack_vertices) {
            free(vertices);
        }
    }

    if (!has_bounds) {
        ZF_LOGE("No region or mesh attachments to render.");
        return -1;
    }

    float content_width = max_x - min_x;
    float content_height = max_y - min_y;
    float scale = fminf(((float)width - 8.0f) / content_width,
                        ((float)height - 8.0f) / content_height);

    scale *= request->options->scale;

    min_x -= 4.0f / scale;
    min_y -= 4.0f / scale;

    spSkeletonClipping* clipper = spSkeletonClipping_create();
    if (clipper == NULL) {
        return -1;
    }

    RasterTransform transform = {
        .min_x = min_x,
        .min_y = min_y,
        .scale = scale,
    };

    for (int i = 0; i < skeleton->slotsCount; i++) {
        spSlot* slot = skeleton->drawOrder[i];
        SpineAttachment* attachment = slot->attachment;

        if (attachment == NULL) {
            spSkeletonClipping_clipEnd(clipper, slot);
            continue;
        }

        if (attachment->type == SP_ATTACHMENT_CLIPPING) {
            spSkeletonClipping_clipStart(clipper, slot, (spClippingAttachment*)attachment);
            continue;
        }

        if (attachment->type != SP_ATTACHMENT_REGION && attachment->type != SP_ATTACHMENT_MESH) {
            spSkeletonClipping_clipEnd(clipper, slot);
            continue;
        }

        if (hidden(request->options, slot->data->name, attachment->name)) {
            spSkeletonClipping_clipEnd(clipper, slot);
            continue;
        }

        RasterShade shade = slot_shade(skeleton, slot);

        spAtlasRegion* region = NULL;
        if (attachment->type == SP_ATTACHMENT_REGION) {
            region = spine_compat_region_atlas_region((spRegionAttachment*)attachment);
        } else {
            region = spine_compat_mesh_atlas_region((spMeshAttachment*)attachment);
        }

        int page_index = page_index_for(pages, region->page->name);
        if (page_index < 0) {
            continue;
        }

        float quad[8];
        unsigned short indices[] = {0, 1, 2, 2, 3, 0};
        float* vertices = quad;
        unsigned short* triangles = indices;
        float* uvs;

        int length = 8;
        int count = 6;

        if (attachment->type == SP_ATTACHMENT_REGION) {
            spRegionAttachment* sprite = (spRegionAttachment*)attachment;
            spine_compat_region_compute_world_vertices(sprite, slot, vertices, 0, 2);
            uvs = sprite->uvs;
        } else {
            spMeshAttachment* mesh = (spMeshAttachment*)attachment;
            length = mesh->super.worldVerticesLength;
            vertices = calloc((size_t)length, sizeof(*vertices));

            if (!vertices) {
                result = -1;
                break;
            }

            spVertexAttachment_computeWorldVertices(&mesh->super, slot, 0, length, vertices, 0, 2);

            triangles = mesh->triangles;
            count = mesh->trianglesCount;
            uvs = mesh->uvs;
        }

        DrawTriangle draw = {
            .page_index = page_index,
            .vertices = vertices,
            .uvs = uvs,
            .transform = transform,
            .shade = shade,
        };

        if (spSkeletonClipping_isClipping(clipper)) {
            spSkeletonClipping_clipTriangles(clipper, vertices, length, triangles, count, uvs, 2);
            draw.vertices = clipper->clippedVertices->items;
            draw.uvs = clipper->clippedUVs->items;

            triangles = clipper->clippedTriangles->items;
            count = clipper->clippedTriangles->size;
        }

        for (int tri = 0; tri <= count - 3; tri += 3) {
            draw.triangle = (RasterTriangle){triangles[tri], triangles[tri + 1],
                                             triangles[tri + 2]};
            if (sink(&draw, user) != 0) {
                result = -1;
                break;
            }
        }

        if (vertices != quad) {
            free(vertices);
        }

        spSkeletonClipping_clipEnd(clipper, slot);
        if (result != 0) {
            break;
        }
    }

    spSkeletonClipping_clipEnd2(clipper);
    spSkeletonClipping_dispose(clipper);

    return result;
}
#endif
