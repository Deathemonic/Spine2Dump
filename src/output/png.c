#include "output/png.h"

#include <limits.h>
#include <stdint.h>
#include <stdlib.h>

#include <spng.h>
#include <zf_log/zf_log.h>

#include "utils/file.h"

typedef struct PngEncodeOptions {
    int compression_level;
    int filter_choice;
} PngEncodeOptions;

static PngEncodeOptions encode_options(PngCompressionPreset preset) {
    switch (preset) {
        case PNG_COMPRESSION_FAST:
            return (PngEncodeOptions){.compression_level = 1,
                                      .filter_choice = SPNG_FILTER_CHOICE_NONE};
        case PNG_COMPRESSION_SMALL:
            return (PngEncodeOptions){.compression_level = 9,
                                      .filter_choice = SPNG_FILTER_CHOICE_ALL};
        case PNG_COMPRESSION_BALANCED:
        default:
            return (PngEncodeOptions){.compression_level = 6,
                                      .filter_choice = SPNG_FILTER_CHOICE_NONE};
    }
}

int png_read(const char* filename, RgbaImage* out) {
    void* file_data = NULL;
    size_t file_size = 0;
    if (file_read_all(filename, &file_data, &file_size) != 0) {
        return -1;
    }

    spng_ctx* ctx = spng_ctx_new(0);
    if (ctx == NULL) {
        free(file_data);
        return -1;
    }

    int error = spng_set_png_buffer(ctx, file_data, file_size);
    struct spng_ihdr ihdr = {};
    if (error == 0) {
        error = spng_get_ihdr(ctx, &ihdr);
    }

    if (!error && (ihdr.width > INT_MAX || ihdr.height > INT_MAX)) {
        spng_ctx_free(ctx);
        free(file_data);
        return -1;
    }

    size_t output_size = 0;
    if (error == 0) {
        error = spng_decoded_image_size(ctx, SPNG_FMT_RGBA8, &output_size);
    }

    unsigned char* pixels = NULL;
    if (error == 0) {
        pixels = malloc(output_size);
        if (pixels == NULL) {
            error = SPNG_EMEM;
        }
    }
    if (error == 0) {
        error = spng_decode_image(ctx, pixels, output_size, SPNG_FMT_RGBA8, 0);
    }

    spng_ctx_free(ctx);
    free(file_data);

    if (error != 0) {
        free(pixels);
        return error;
    }

    *out = (RgbaImage){
        .pixels = pixels,
        .width = (int)ihdr.width,
        .height = (int)ihdr.height,
    };
    return 0;
}

static int encode_png(const char* filename, const RgbaImage* image, PngCompressionPreset preset) {
    if (image->width <= 0 || image->height <= 0 ||
        (size_t)image->width > SIZE_MAX / 4 / (size_t)image->height) {
        return -1;
    }

    PngEncodeOptions options = encode_options(preset);
    spng_ctx* ctx = spng_ctx_new(SPNG_CTX_ENCODER);
    if (ctx == NULL) {
        return -1;
    }

    struct spng_ihdr ihdr = {};
    ihdr.width = (uint32_t)image->width;
    ihdr.height = (uint32_t)image->height;
    ihdr.color_type = SPNG_COLOR_TYPE_TRUECOLOR_ALPHA;
    ihdr.bit_depth = 8;

    int error = spng_set_ihdr(ctx, &ihdr);
    if (error == 0) {
        error = spng_set_option(ctx, SPNG_ENCODE_TO_BUFFER, 1);
    }
    if (error == 0) {
        error = spng_set_option(ctx, SPNG_IMG_COMPRESSION_LEVEL, options.compression_level);
    }
    if (error == 0) {
        error = spng_set_option(ctx, SPNG_FILTER_CHOICE, options.filter_choice);
    }
    if (error == 0) {
        error = spng_encode_image(ctx, image->pixels,
                                  (size_t)image->width * (size_t)image->height * 4, SPNG_FMT_PNG,
                                  SPNG_ENCODE_FINALIZE);
    }

    void* png = NULL;
    size_t png_size = 0;
    if (error == 0) {
        png = spng_get_png_buffer(ctx, &png_size, &error);
    }

    if (error == 0) {
        if (file_write_all(filename, png, png_size) != 0) {
            error = -1;
        }
    }

    free(png);
    spng_ctx_free(ctx);
    return error;
}

int png_write(const PngOutput* request) {
    RgbaImage cropped = {};
    const RgbaImage* output = render_canvas_select_output(request->image, request->options,
                                                          request->forced_crop, &cropped);
    int result = encode_png(request->output_path, output, request->options->png_compression);
    rgba_image_free(&cropped);
    if (result != 0) {
        ZF_LOGE("Could not write PNG: %s", request->output_path);
        return -1;
    }
    return 0;
}
