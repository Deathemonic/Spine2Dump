#include "assets/version.h"

#include <errno.h>
#include <limits.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include <yyjson.h>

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

static int read_json_version(const char* text, size_t size, SpineVersion* version) {
    yyjson_doc* doc = yyjson_read(text, size, 0);
    if (!doc) {
        return -1;
    }

    yyjson_val* root = yyjson_doc_get_root(doc);
    yyjson_val* spine = yyjson_obj_get(yyjson_obj_get(root, "skeleton"), "spine");
    yyjson_val* bones = yyjson_obj_get(root, "bones");
    const char* value = yyjson_get_str(spine);
    size_t length = yyjson_get_len(spine);
    int result = -1;
    if (!value || length >= sizeof(version->text) || strlen(value) != length ||
        !yyjson_arr_size(bones)) {
        goto cleanup;
    }

    size_t index, count;
    yyjson_val* bone;
    yyjson_arr_foreach(bones, index, count, bone) {
        const char* name = yyjson_get_str(yyjson_obj_get(bone, "name"));
        if (!name || !*name) {
            goto cleanup;
        }
    }

    memcpy(version->text, value, length + 1);
    result = parse_version(version);

cleanup:
    yyjson_doc_free(doc);
    return result;
}

static int read_binary_version(const unsigned char* data, size_t size, SpineVersion* version) {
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

    return result;
}

int version_read(const char* path, SpineVersion* version) {
    void* contents = nullptr;
    size_t size;
    if (file_read_all(path, &contents, &size) != 0) {
        return -1;
    }

    *version = (SpineVersion){};
    size_t text_size = size;
    const char* text = file_skip_utf8_bom(contents, &text_size);
    int result = read_json_version(text, text_size, version);
    version->json = result == 0;
    if (!version->json) {
        result = read_binary_version(contents, size, version);
    }

    free(contents);
    return result;
}
