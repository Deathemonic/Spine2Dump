#include "assets/scan.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include <sys/stat.h>
#include <uv.h>
#include <zf_log/zf_log.h>

#include "utils/path.h"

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

static int scan_entry(const char* child, bool is_dir, AssetBundle* bundle) {
    if (is_dir) {
        return scan_dir(child, bundle);
    }

    if (path_has_suffix(child, ".skel")) {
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
    size_t stem = strlen(skeleton) - strlen(".skel");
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
    size_t length = strlen(name) - strlen(".skel");

    if (!length || (length <= 2 && strspn(name, ".") >= length)) {
        return nullptr;
    }

    bool duplicate = false;

    for (size_t i = 0; i < skeletons->count; i++) {
        const char* other = skeletons->items[i];
        const char* base = path_basename(other);

        if (other == skeleton || strlen(base) != strlen(name) || strncmp(base, name, length)) {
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

int assets_scan(const char* input_dir, AssetBundle* bundle) {
    *bundle = (AssetBundle){};
    return scan_dir(input_dir, bundle);
}
