#include "assets/version.h"

#include <errno.h>
#include <limits.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include <zf_log/zf_log.h>

#include "utils/file.h"

typedef struct DataInput {
    const unsigned char* cursor;
    const unsigned char* end;
} DataInput;

static int read_length(DataInput* input, size_t* length) {
    uint32_t value = 0;
    for (unsigned shift = 0; shift < 32 && input->cursor < input->end; shift += 7) {
        unsigned byte = *input->cursor++;
        if (shift == 28 && byte > 7) {
            return -1;
        }

        value |= (byte & 0x7fu) << shift;
        if (!(byte & 0x80u)) {
            *length = value;
            return 0;
        }
    }

    return -1;
}

static int read_string(DataInput* input, SpineVersion* version) {
    size_t length;
    if (read_length(input, &length) != 0) {
        return -1;
    }

    // Spine encodes null as zero and all other strings as byte count plus one.
    if (length == 0) {
        return version == NULL ? 0 : -1;
    }

    size_t bytes = length - 1;
    if (bytes > (size_t)(input->end - input->cursor)) {
        return -1;
    }

    if (version != NULL) {
        if (length > sizeof(version->text)) {
            return -1;
        }

        memcpy(version->text, input->cursor, bytes);
        version->text[bytes] = '\0';
    }

    input->cursor += bytes;
    return 0;
}

static int parse_version(SpineVersion* result) {
    const char* version = result->text;
    char* end = NULL;
    errno = 0;

    long major_value = strtol(version, &end, 10);
    if (errno == ERANGE || major_value < 0 || major_value > INT_MAX || end == version ||
        *end != '.') {
        return -1;
    }

    const char* minor_start = end + 1;
    long minor_value = strtol(minor_start, &end, 10);

    if (errno == ERANGE || minor_value < 0 || minor_value > INT_MAX || end == minor_start ||
        (*end != '\0' && *end != '.')) {
        return -1;
    }

    result->major = (int)major_value;
    result->minor = (int)minor_value;

    return 0;
}

int version_read(const char* path, SpineVersion* version) {
    void* contents = nullptr;
    size_t size;
    if (file_read_all(path, &contents, &size) != 0 || size == 0) {
        ZF_LOGE("Could not open skeleton: %s", path);
        free(contents);
        return -1;
    }

    const unsigned char* data = contents;
    DataInput input = {.cursor = data, .end = data + size};

    // Older - Use a string hash.
    // Newer - Start with eight hash bytes.
    int result = -1;
    if (read_string(&input, nullptr) == 0 && read_string(&input, version) == 0) {
        result = parse_version(version);
    }

    if (result != 0 && size > 8) {
        input.cursor = data + 8;

        if (read_string(&input, version) == 0) {
            result = parse_version(version);
        }
    }

    free(contents);

    return result;
}
