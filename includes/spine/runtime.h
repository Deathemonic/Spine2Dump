#ifndef SPINE2DUMP_SPINE_RUNTIME_H
#define SPINE2DUMP_SPINE_RUNTIME_H

#include "assets/atlas.h"
#include "shared/types.h"
#include "spine/compat.h"

typedef struct {
    SpineSkeletonData* data;
    const AtlasPages* pages;
    const DumpOptions* options;
} ExportJob;

const char* slot_name_at(SpineSkeletonData* data, int index);
void list_expressions(SpineSkeletonData* data);
int dump_expressions(const ExportJob* job);
int dump_animations(const ExportJob* job);

#endif
