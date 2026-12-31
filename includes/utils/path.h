#ifndef SPINE2DUMP_UTILS_PATH_H
#define SPINE2DUMP_UTILS_PATH_H

#include <stddef.h>

bool path_has_suffix(const char* path, const char* suffix);
int path_join(const char* left, const char* right, char* buffer, size_t buffer_size);
void path_dirname(const char* path, char* buffer, size_t buffer_size);
const char* path_basename(const char* path);
void path_sanitize(const char* input, char* output, size_t output_size);
void path_make_dirs(const char* path);

#endif
