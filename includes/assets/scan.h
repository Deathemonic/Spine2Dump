#ifndef SPINE2DUMP_ASSETS_SCAN_H
#define SPINE2DUMP_ASSETS_SCAN_H

#include <stddef.h>

typedef struct {
    char** items;
    size_t count;
    size_t capacity;
} StringList;

typedef struct {
    StringList skel_files;
    StringList atlas_files;
    StringList png_files;
} AssetBundle;

void assets_free(AssetBundle* bundle);
int assets_scan(const char* input_dir, AssetBundle* bundle);

const char* assets_atlas(const AssetBundle* bundle, const char* skeleton);
const char* assets_relative(const StringList* skeletons, const char* skeleton, const char* root);
size_t assets_stem_length(const char* skeleton);

#endif
