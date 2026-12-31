#include "spine/runtime.h"

#include <limits.h>
#include <stdio.h>
#include <stdlib.h>

#if !RUNTIME_AT_LEAST(4, 3)
    #include <spine/extension.h>
#endif
#include <zf_log/zf_log.h>

#include "spine/backend.h"
#include "spine/compat.h"
#include "utils/display.h"
#include "utils/file.h"
#include "utils/path.h"

typedef struct {
    SpineSkeletonData* data;
    DisplayTree* tree;
    int printed;
} SkinInfo;

typedef struct {
    SpineAtlas* atlas;
    SpineSkeletonBinary* binary;
    SpineSkeletonJson* json;
    SpineSkeletonData* data;
} SkeletonAsset;

static int inspect(const SpineFiles* files);
static int dump(const SpineFiles* files, const DumpOptions* options);

const SpineBackend SPINE_BACKEND = {
    .major = RUNTIME_MAJOR,
    .minor = RUNTIME_MINOR,
    .inspect = inspect,
    .dump = dump,
};

#if RUNTIME_AT_LEAST(4, 3)
static SpineAtlas* load_atlas(const char* path) {
    void* contents = nullptr;
    size_t size;
    if (file_read_all(path, &contents, &size) != 0) {
        return nullptr;
    }
    if (size > INT_MAX) {
        free(contents);
        return nullptr;
    }
    spine_atlas_result result = spine_atlas_load(contents);
    free(contents);
    SpineAtlas* atlas = spine_atlas_result_get_atlas(result);
    spine_atlas_result_dispose(result);
    return atlas;
}
#else
void _spAtlasPage_createTexture(spAtlasPage* self, const char* path) {
    (void)path;
    self->rendererObject = NULL;
}

void _spAtlasPage_disposeTexture(spAtlasPage* self) {
    self->rendererObject = NULL;
}

char* _spUtil_readFile(const char* path, int* length) {
    void* data = NULL;
    size_t size = 0;
    if (file_read_all(path, &data, &size) != 0) {
        ZF_LOGE("Failed to read file: %s", path);
        return NULL;
    }
    if (size > INT_MAX) {
        free(data);
        return NULL;
    }

    *length = (int)size;
    return data;
}

static SpineAtlas* load_atlas(const char* path) {
    return spAtlas_createFromFile(path, NULL);
}
#endif

const char* slot_name_at(SpineSkeletonData* data, int index) {
    if (index < 0 || index >= SLOT_COUNT(data)) {
        return "<unknown-slot>";
    }
#if RUNTIME_AT_LEAST(4, 3)
    return spine_slot_data_get_name(
        spine_array_slot_data_buffer(spine_skeleton_data_get_slots(data))[index]);
#else
    return data->slots[index]->name;
#endif
}

static void show_attachment(int slot_index,
                            const char* attachment_name,
                            SpineAttachment* attachment,
                            void* user) {
    (void)attachment;
    SkinInfo* context = user;
    const char* slot_name = slot_name_at(context->data, slot_index);

    char line[512];
    snprintf(line, sizeof(line), "%s/%s", slot_name, attachment_name);
    display_tree_add(context->tree, 1, line);
    context->printed++;
}

static void show_skin(SpineSkeletonData* data, SpineSkin* skin, DisplayTree* tree) {
    SkinInfo context = {
        .data = data,
        .tree = tree,
        .printed = 0,
    };
    spine_compat_visit_skin_entries(skin, show_attachment, &context);

    if (context.printed == 0) {
        display_tree_add(tree, 1, "<no attachments>");
    }
}

static void free_asset(SkeletonAsset* asset) {
    if (asset->data) {
        SKELETON_DATA_DISPOSE(asset->data);
    }

    if (asset->binary) {
        SKELETON_BINARY_DISPOSE(asset->binary);
    }

    if (asset->json) {
        SKELETON_JSON_DISPOSE(asset->json);
    }

    ATLAS_DISPOSE(asset->atlas);
}

static void log_load_error(const char* path, const char* error) {
    ZF_LOGE("Spine-c could not load skeleton: %s: %s", path, error == NULL ? "<none>" : error);
}

static SpineSkeletonData* read_binary(SkeletonAsset* asset, const char* path) {
    asset->binary = SKELETON_BINARY_CREATE(asset->atlas);
    if (asset->binary == NULL) {
        ZF_LOGE("Spine-c could not create binary loader.");
        return NULL;
    }

    SpineSkeletonData* data = SKELETON_BINARY_READ_SKELETON_DATA_FILE(asset->binary, path);
    if (data == NULL) {
        log_load_error(path, SKELETON_BINARY_ERROR(asset->binary));
    }
    return data;
}

static SpineSkeletonData* read_json(SkeletonAsset* asset, const char* path) {
    asset->json = SKELETON_JSON_CREATE(asset->atlas);
    if (asset->json == NULL) {
        ZF_LOGE("Spine-c could not create JSON loader.");
        return NULL;
    }

    void* contents = nullptr;
    size_t size;
    if (file_read_all(path, &contents, &size) != 0) {
        ZF_LOGE("Could not read JSON skeleton: %s", path);
        return nullptr;
    }

    const char* text = file_skip_utf8_bom(contents, &size);
    SpineSkeletonData* data = SKELETON_JSON_READ_SKELETON_DATA(asset->json, text);
    free(contents);

    if (data == NULL) {
        log_load_error(path, SKELETON_JSON_ERROR(asset->json));
    }

    return data;
}

static SpineSkeletonData* load_asset(const SpineFiles* files, SkeletonAsset* out) {
    *out = (SkeletonAsset){.atlas = load_atlas(files->atlas)};
    if (out->atlas == NULL) {
        ZF_LOGE("Spine-c could not load atlas: %s", files->atlas);
        return NULL;
    }

    out->data = files->json ? read_json(out, files->skeleton) : read_binary(out, files->skeleton);
    if (out->data == NULL) {
        free_asset(out);
    }

    return out->data;
}

static int inspect(const SpineFiles* files) {
    SkeletonAsset asset;
    SpineSkeletonData* data = load_asset(files, &asset);

    if (data == NULL) {
        return -1;
    }

    char title[128];
    snprintf(title, sizeof(title), "Spine2D %s load result", RUNTIME_VERSION);
    DisplayTable* kv = display_kv_create(title);
    display_kv_row(kv, "skeleton", files->skeleton);
    display_kv_row(kv, "atlas", files->atlas);
    display_kv_row(kv, "version",
                   SKELETON_VERSION(data) == NULL ? "<unknown>" : SKELETON_VERSION(data));
    display_kv_rowf(kv, "bounds", "%.2f %.2f %.2f %.2f", SKELETON_X(data), SKELETON_Y(data),
                    SKELETON_WIDTH(data), SKELETON_HEIGHT(data));
    display_kv_rowf(kv, "bones", "%d", BONE_COUNT(data));
    display_kv_rowf(kv, "slots", "%d", SLOT_COUNT(data));
    display_kv_rowf(kv, "skins", "%d", SKIN_COUNT(data));
    display_kv_rowf(kv, "animations", "%d", ANIMATION_COUNT(data));
    display_kv_print(kv);

    char anim_title[64];
    snprintf(anim_title, sizeof(anim_title), "Animations (%d)", ANIMATION_COUNT(data));
    DisplayTable* animations = display_table_create(anim_title);
    display_table_header(animations, "name", "duration", NULL);

    if (ANIMATION_COUNT(data) == 0) {
        display_table_row(animations, "<none>", "", NULL);
    }

    for (int i = 0; i < ANIMATION_COUNT(data); i++) {
        SpineAnimation* animation = ANIMATION_AT(data, i);
        char duration[32];
        snprintf(duration, sizeof(duration), "%.3fs", ANIMATION_DURATION(animation));
        display_table_row(animations, ANIMATION_NAME(animation), duration, NULL);
    }

    display_table_print(animations);

    char skins_title[64];
    snprintf(skins_title, sizeof(skins_title), "Skins (%d)", SKIN_COUNT(data));
    DisplayTree* skins = display_tree_create(skins_title);

    if (SKIN_COUNT(data) == 0) {
        display_tree_add(skins, 0, "<none>");
    }

    for (int i = 0; i < SKIN_COUNT(data); i++) {
        SpineSkin* skin = SKIN_AT(data, i);
        display_tree_add(skins, 0, SKIN_NAME(skin));
        show_skin(data, skin, skins);
    }

    display_tree_print(skins);

    list_expressions(data);
    free_asset(&asset);
    return 0;
}

static int load_pages(SpineAtlas* atlas, const char* dir, AtlasPages* pages) {
#if RUNTIME_AT_LEAST(4, 3)
    spine_array_atlas_page list = spine_atlas_get_pages(atlas);
    int count = (int)spine_array_atlas_page_size(list);
#else
    int count = 0;
    for (const spAtlasPage* page = atlas->pages; page; page = page->next) {
        count++;
    }

#endif
    pages->items = calloc((size_t)count, sizeof(*pages->items));
    if (!pages->items) {
        return -1;
    }

#if RUNTIME_AT_LEAST(4, 3)
    for (int i = 0; i < count; i++) {
        const char* name = spine_atlas_page_get_name(spine_array_atlas_page_buffer(list)[i]);
#else
    for (const spAtlasPage* page = atlas->pages; page; page = page->next) {
        const char* name = page->name;
#endif
        if (atlas_load_page(&pages->items[pages->count], dir, name) != 0) {
            return -1;
        }
        pages->count++;
    }

    return 0;
}

static int dump(const SpineFiles* files, const DumpOptions* options) {
    SkeletonAsset asset;
    if (!load_asset(files, &asset)) {
        return -1;
    }

    char dir[OUTPUT_PATH_SIZE];
    path_dirname(files->atlas, dir, sizeof(dir));
    path_make_dirs(options->output_dir);

    AtlasPages pages = {};
    int result = load_pages(asset.atlas, dir, &pages);
    if (result == 0) {
        const ExportJob job = {.data = asset.data, .pages = &pages, .options = options};
        result = options->stills ? dump_expressions(&job) : dump_animations(&job);
    }

    atlas_free_pages(&pages);
    free_asset(&asset);
    return result;
}
