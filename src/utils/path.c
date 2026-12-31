#include "utils/path.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

#if defined(_WIN32)
    #include <direct.h>
    #define PATH_SEP '\\'
#else
    #include <sys/stat.h>
    #define PATH_SEP '/'
#endif

static int path_has_trailing_separator(const char* path) {
    size_t length = strlen(path);
    return length > 0 && (path[length - 1] == '/' || path[length - 1] == '\\');
}

static void make_dir_if_needed(const char* path) {
#if defined(_WIN32)
    _mkdir(path);
#else
    mkdir(path, 0777);
#endif
}

bool path_has_suffix(const char* path, const char* suffix) {
    size_t path_length = strlen(path);
    size_t suffix_length = strlen(suffix);
    if (suffix_length > path_length) {
        return false;
    }

    const char* start = path + path_length - suffix_length;
    for (size_t i = 0; i < suffix_length; i++) {
        if (tolower((unsigned char)start[i]) != tolower((unsigned char)suffix[i])) {
            return false;
        }
    }
    return true;
}

int path_join(const char* left, const char* right, char* buffer, size_t buffer_size) {
    int needs_sep = left[0] != '\0' && !path_has_trailing_separator(left);
    int written = snprintf(buffer, buffer_size, "%s%s%s", left,
                           needs_sep ? (char[]){PATH_SEP, '\0'} : "", right);
    return written >= 0 && (size_t)written < buffer_size ? 0 : -1;
}

static const char* last_separator(const char* path) {
    const char* slash = strrchr(path, '/');
    const char* backslash = strrchr(path, '\\');
    return !backslash || (slash && slash > backslash) ? slash : backslash;
}

void path_dirname(const char* path, char* buffer, size_t buffer_size) {
    if (!buffer_size) {
        return;
    }

    const char* last = last_separator(path);
    if (last == NULL) {
        snprintf(buffer, buffer_size, ".");
        return;
    }

    size_t length = (size_t)(last - path);
    if (length >= buffer_size) {
        length = buffer_size - 1;
    }
    memcpy(buffer, path, length);
    buffer[length] = '\0';
}

const char* path_basename(const char* path) {
    const char* last = last_separator(path);
    return last == NULL ? path : last + 1;
}

void path_sanitize(const char* input, char* output, size_t output_size) {
    if (!output_size) {
        return;
    }

    size_t written = 0;
    for (size_t i = 0; input[i] != '\0' && written + 1 < output_size; i++) {
        char c = input[i];
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
            c == '_' || c == '-') {
            output[written++] = c;
        } else {
            output[written++] = '_';
        }
    }
    output[written] = '\0';
}

void path_make_dirs(const char* path) {
    char copy[1024];
    int written = snprintf(copy, sizeof(copy), "%s", path);

    if (written < 0 || (size_t)written >= sizeof(copy)) {
        return;
    }

    for (char* cursor = copy; *cursor != '\0'; cursor++) {
        if (*cursor == '/' || *cursor == '\\') {
            char saved = *cursor;
            *cursor = '\0';
            if (copy[0] != '\0') {
                make_dir_if_needed(copy);
            }
            *cursor = saved;
        }
    }
    make_dir_if_needed(copy);
}
