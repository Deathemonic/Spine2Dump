#ifndef SPINE2DUMP_ASSETS_ATLAS_H
#define SPINE2DUMP_ASSETS_ATLAS_H

#include "assets/scan.h"
#include "render/canvas.h"

typedef struct {
    size_t referenced;
    size_t found;
    size_t missing;
} AtlasPageStats;

typedef struct {
    const char* name;
    RgbaImage image;
} AtlasPage;

typedef struct {
    AtlasPage* items;
    int count;
} AtlasPages;

int atlas_validate(const AssetBundle* bundle, AtlasPageStats* stats);
int atlas_load_page(AtlasPage* page, const char* dir, const char* name);
void atlas_free_pages(AtlasPages* pages);

#endif
