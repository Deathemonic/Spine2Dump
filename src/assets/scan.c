#include "assets/scan.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include <sys/stat.h>
#include <uv.h>
#include <zf_log/zf_log.h>

#include "assets/version.h"
#include "utils/path.h"

static const char SKELETON_BINARY_EXTENSION[] = ".skel";
static const char SKELETON_JSON_EXTENSION[] = ".json";

static int string_list_push(StringList* list, const char* value) {
    if (list->count == list->capacity) {
        if (list->capacity > SIZE_MAX / sizeof(*list->items) / 2) {
            return -1;
        }

        size_t new_capacity = list->capacity == 0 ? 16 : list->capacity * 2;
        char** new_items = realloc(list->items, new_capacity * sizeof(*new_items));

        if (new_items == NULL) {
            return -1;
        }

        list->items = new_items;
        list->capacity = new_capacity;
    }

    list->items[list->count] = strdup(value);
    if (list->items[list->count] == NULL) {
        return -1;
    }

    list->count++;
    return 0;
}

static void string_list_free(StringList* list) {
    for (size_t i = 0; i < list->count; i++) {
        free(list->items[i]);
    }

    free(list->items);

    list->items = NULL;
    list->count = 0;
    list->capacity = 0;
}

static int scan_dir(const char* root, AssetBundle* bundle);

static bool is_json_skeleton(const char* path) {
    SpineVersion version;
    return version_read(path, &version) == 0 && version.json;
}

static int scan_entry(const char* child, bool is_dir, AssetBundle* bundle) {
    if (is_dir) {
        return scan_dir(child, bundle);
    }

    if (path_has_suffix(child, SKELETON_BINARY_EXTENSION)) {
        return string_list_push(&bundle->skel_files, child);
    }

    if (path_has_suffix(child, SKELETON_JSON_EXTENSION)) {
        if (!is_json_skeleton(child)) {
            ZF_LOGD("Skipping JSON without a Spine skeleton header: %s", child);
            return 0;
        }
        return string_list_push(&bundle->skel_files, child);
    }

    if (path_has_suffix(child, ".atlas")) {
        return string_list_push(&bundle->atlas_files, child);
    }

    if (path_has_suffix(child, ".png")) {
        return string_list_push(&bundle->png_files, child);
    }

    return 0;
}

static int scan_dir(const char* root, AssetBundle* bundle) {
    uv_fs_t req;

    if (uv_fs_scandir(NULL, &req, root, 0, NULL) < 0) {
        ZF_LOGE("Could not read directory: %s", root);
        uv_fs_req_cleanup(&req);
        return -1;
    }

    int result = 0;
    uv_dirent_t entry;

    while (result == 0) {
        int status = uv_fs_scandir_next(&req, &entry);

        if (status == UV_EOF) {
            break;
        }

        if (status < 0) {
            ZF_LOGE("Could not read directory %s: %s", root, uv_strerror(status));
            result = -1;
            break;
        }

        char child[4096];
        if (path_join(root, entry.name, child, sizeof(child)) != 0) {
            ZF_LOGE("Path is too long under: %s", root);
            result = -1;
            break;
        }

        bool is_dir;
        if (entry.type == UV_DIRENT_DIR) {
            is_dir = true;
        } else if (entry.type == UV_DIRENT_FILE) {
            is_dir = false;
        } else {
            uv_fs_t stat_req;

            if (uv_fs_lstat(NULL, &stat_req, child, NULL) != 0) {
                uv_fs_req_cleanup(&stat_req);
                continue;
            }

            const auto type = stat_req.statbuf.st_mode & S_IFMT;
            uv_fs_req_cleanup(&stat_req);

            if (type != S_IFDIR && type != S_IFREG) {
                continue;
            }

            is_dir = type == S_IFDIR;
        }

        result = scan_entry(child, is_dir, bundle);
    }

    uv_fs_req_cleanup(&req);

    return result;
}

const char* assets_atlas(const AssetBundle* bundle, const char* skeleton) {
    const StringList* atlases = &bundle->atlas_files;

    size_t dir = (size_t)(path_basename(skeleton) - skeleton);
    size_t stem = assets_stem_length(skeleton);
    size_t nearby = 0;

    const char* candidate = nullptr;

    for (size_t i = 0; i < atlases->count; i++) {
        const char* atlas = atlases->items[i];

        if ((size_t)(path_basename(atlas) - atlas) != dir || strncmp(skeleton, atlas, dir)) {
            continue;
        }

        if (strlen(atlas) == stem + strlen(".atlas") && !strncmp(skeleton, atlas, stem)) {
            return atlas;
        }

        candidate = atlas;
        nearby++;
    }

    if (nearby == 1) {
        return candidate;
    }

    if (!nearby && atlases->count == 1 && bundle->skel_files.count == 1) {
        return atlases->items[0];
    }

    ZF_LOGE("No unambiguous atlas for %s", skeleton);

    return nullptr;
}

const char* assets_relative(const StringList* skeletons, const char* skeleton, const char* root) {
    const char* name = path_basename(skeleton);
    size_t length = assets_stem_length(name);

    if (!length || (length <= 2 && strspn(name, ".") >= length)) {
        return nullptr;
    }

    bool duplicate = false;

    for (size_t i = 0; i < skeletons->count; i++) {
        const char* other = skeletons->items[i];
        const char* base = path_basename(other);

        if (other == skeleton || assets_stem_length(base) != length ||
            strncmp(base, name, length)) {
            continue;
        }

        size_t dir = (size_t)(name - skeleton);

        if ((size_t)(base - other) == dir && !strncmp(skeleton, other, dir)) {
            return nullptr;
        }

        duplicate = true;
    }

    if (!duplicate) {
        return name;
    }

    const char* relative = skeleton + strlen(root);

    return relative + (*relative == '/' || *relative == '\\');
}

void assets_free(AssetBundle* bundle) {
    string_list_free(&bundle->skel_files);
    string_list_free(&bundle->atlas_files);
    string_list_free(&bundle->png_files);
}

size_t assets_stem_length(const char* skeleton) {
    const char* extension = strrchr(path_basename(skeleton), '.');
    return extension ? (size_t)(extension - skeleton) : strlen(skeleton);
}

static bool has_binary_sibling(const StringList* skeletons, const char* skeleton) {
    size_t stem = assets_stem_length(skeleton);

    for (size_t i = 0; i < skeletons->count; i++) {
        const char* other = skeletons->items[i];

        if (other && path_has_suffix(other, SKELETON_BINARY_EXTENSION) &&
            assets_stem_length(other) == stem && !strncmp(other, skeleton, stem)) {
            return true;
        }
    }

    return false;
}

// Exports often ship both formats side by side; keep the binary one.
static void drop_shadowed_json(StringList* skeletons) {
    for (size_t i = 0; i < skeletons->count; i++) {
        char* skeleton = skeletons->items[i];

        if (path_has_suffix(skeleton, SKELETON_JSON_EXTENSION) &&
            has_binary_sibling(skeletons, skeleton)) {
            ZF_LOGD("Preferring %s over %s", SKELETON_BINARY_EXTENSION, skeleton);
            free(skeleton);
            skeletons->items[i] = nullptr;
        }
    }

    size_t kept = 0;
    for (size_t i = 0; i < skeletons->count; i++) {
        if (skeletons->items[i]) {
            skeletons->items[kept++] = skeletons->items[i];
        }
    }
    skeletons->count = kept;
}

int assets_scan(const char* input_dir, AssetBundle* bundle) {
    *bundle = (AssetBundle){};
    if (scan_dir(input_dir, bundle) != 0) {
        return -1;
    }

    drop_shadowed_json(&bundle->skel_files);
    return 0;
}
