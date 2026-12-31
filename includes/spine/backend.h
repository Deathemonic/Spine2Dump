#ifndef SPINE2DUMP_SPINE_BACKEND_H
#define SPINE2DUMP_SPINE_BACKEND_H

#include "shared/types.h"

typedef struct {
    const char* skeleton;
    const char* atlas;
    bool json;
} SpineFiles;

typedef struct {
    int major;
    int minor;
    int (*inspect)(const SpineFiles* files);
    int (*dump)(const SpineFiles* files, const DumpOptions* options);
} SpineBackend;

int spine_inspect(const char* input_dir);
int spine_dump(const DumpOptions* options);

#endif
