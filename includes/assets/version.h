#ifndef SPINE2DUMP_ASSETS_VERSION_H
#define SPINE2DUMP_ASSETS_VERSION_H

typedef struct {
    char text[32];
    int major;
    int minor;
    bool json;
} SpineVersion;

int version_read(const char* path, SpineVersion* version);

#endif
