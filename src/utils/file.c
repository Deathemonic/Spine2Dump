#include "utils/file.h"

#include <limits.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include <uv.h>

static int close_file(int fd) {
    uv_fs_t req;
    int status = uv_fs_close(NULL, &req, fd, NULL);
    uv_fs_req_cleanup(&req);
    return status;
}

static unsigned chunk_size(size_t remaining) {
    return remaining > INT_MAX ? INT_MAX : (unsigned)remaining;
}

int file_read_all(const char* path, void** data, size_t* size) {
    if (!path || !data || !size) {
        return -1;
    }

    uv_fs_t req;
    int fd = uv_fs_open(NULL, &req, path, UV_FS_O_RDONLY, 0, NULL);
    uv_fs_req_cleanup(&req);

    if (fd < 0) {
        return -1;
    }

    char* buffer = NULL;
    int status = uv_fs_fstat(NULL, &req, fd, NULL);
    uint64_t length = status == 0 ? req.statbuf.st_size : 0;

    uv_fs_req_cleanup(&req);
    if (status != 0 || length > PTRDIFF_MAX) {
        goto fail;
    }

    buffer = malloc((size_t)length + 1);
    if (!buffer) {
        goto fail;
    }

    size_t total = 0;
    while (total < length) {
        uv_buf_t iov = uv_buf_init(buffer + total, chunk_size((size_t)length - total));
        int count = uv_fs_read(NULL, &req, fd, &iov, 1, (int64_t)total, NULL);
        uv_fs_req_cleanup(&req);

        if (count <= 0) {
            goto fail;
        }

        total += (size_t)count;
    }

    if (close_file(fd) != 0) {
        free(buffer);
        return -1;
    }

    buffer[total] = '\0';
    *data = buffer;
    *size = total;
    return 0;

fail:
    close_file(fd);
    free(buffer);
    return -1;
}

const char* file_skip_utf8_bom(const char* text, size_t* size) {
    static const char bom[] = "\xEF\xBB\xBF";
    if (*size >= sizeof(bom) - 1 && !memcmp(text, bom, sizeof(bom) - 1)) {
        *size -= sizeof(bom) - 1;
        return text + sizeof(bom) - 1;
    }

    return text;
}

int file_write_all(const char* path, const void* data, size_t size) {
    if (!path || size > PTRDIFF_MAX || (size && !data)) {
        return -1;
    }

    uv_fs_t req;
    int fd = uv_fs_open(NULL, &req, path, UV_FS_O_WRONLY | UV_FS_O_CREAT | UV_FS_O_TRUNC, 0644,
                        NULL);
    uv_fs_req_cleanup(&req);

    if (fd < 0) {
        return -1;
    }

    size_t total = 0;
    while (total < size) {
        uv_buf_t iov = uv_buf_init((char*)data + total, chunk_size(size - total));
        int count = uv_fs_write(NULL, &req, fd, &iov, 1, (int64_t)total, NULL);
        uv_fs_req_cleanup(&req);

        if (count <= 0) {
            close_file(fd);
            return -1;
        }

        total += (size_t)count;
    }

    return close_file(fd) == 0 ? 0 : -1;
}
