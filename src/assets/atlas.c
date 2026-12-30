#include "assets/atlas.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

#include <zf_log/zf_log.h>

#include "output/png.h"
#include "utils/file.h"
#include "utils/path.h"

static char* trim_line(char* line) {
    while (*line != '\0' && isspace((unsigned char)*line)) {
        line++;
    }

    char* end = line + strlen(line);
    while (end > line && isspace((unsigned char)end[-1])) {
        end--;
    }
    *end = '\0';
    return line;
}

static bool has_page(const StringList* png_files, const char* atlas, const char* page_name) {
    char dir[4096];
    char path[4096];
    path_dirname(atlas, dir, sizeof(dir));

    if (path_join(dir, page_name, path, sizeof(path)) != 0) {
        return false;
    }

    for (size_t i = 0; i < png_files->count; i++) {
        if (strcmp(png_files->items[i], path) == 0) {
            return true;
        }
    }

    return false;
}

static int is_page(const char* line) {
    if (*line == '\0' || strchr(line, ':') != NULL) {
        return 0;
    }

    return path_has_suffix(line, ".png");
}

int atlas_validate(const AssetBundle* bundle, AtlasPageStats* stats) {
    const StringList* atlas_files = &bundle->atlas_files;
    const StringList* png_files = &bundle->png_files;
    *stats = (AtlasPageStats){};

    for (size_t i = 0; i < atlas_files->count; i++) {
        void* contents = NULL;
        size_t size = 0;

        if (file_read_all(atlas_files->items[i], &contents, &size) != 0) {
            ZF_LOGE("Could not open atlas: %s", atlas_files->items[i]);
            return -1;
        }

        char* text = realloc(contents, size + 1);
        if (text == NULL) {
            free(contents);
            return -1;
        }
        text[size] = '\0';

        char* cursor = text;
        while (cursor < text + size) {
            char* line = cursor;
            char* newline = strchr(cursor, '\n');

            if (newline != NULL) {
                *newline = '\0';
                cursor = newline + 1;
            } else {
                cursor = text + size;
            }

            char* trimmed = trim_line(line);
            if (!is_page(trimmed)) {
                continue;
            }

            stats->referenced++;
            if (has_page(png_files, atlas_files->items[i], trimmed)) {
                stats->found++;
            } else {
                stats->missing++;
                ZF_LOGE("Missing atlas page '%s' referenced by %s", trimmed, atlas_files->items[i]);
            }
        }

        free(text);
    }

    return stats->missing == 0 ? 0 : -1;
}

int atlas_load_page(AtlasPage* page, const char* dir, const char* name) {
    char path[OUTPUT_PATH_SIZE];
    if (!name || path_join(dir, name, path, sizeof(path)) != 0) {
        ZF_LOGE("Invalid atlas page path under %s", dir);
        return -1;
    }

    if (png_read(path, &page->image) != 0) {
        ZF_LOGE("Could not load atlas page PNG: %s", path);
        return -1;
    }

    page->name = name;
    return 0;
}

void atlas_free_pages(AtlasPages* pages) {
    for (int i = 0; i < pages->count; i++) {
        rgba_image_free(&pages->items[i].image);
    }

    free(pages->items);
    *pages = (AtlasPages){};
}
