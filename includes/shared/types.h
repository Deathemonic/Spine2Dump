#ifndef SPINE2DUMP_SHARED_TYPES_H
#define SPINE2DUMP_SHARED_TYPES_H

#include "shared/constants.h"

typedef enum PngCompressionPreset {
    PNG_COMPRESSION_FAST = 0,
    PNG_COMPRESSION_BALANCED = 1,
    PNG_COMPRESSION_SMALL = 2
} PngCompressionPreset;

typedef enum RenderTrimMode {
    RENDER_TRIM_NONE = 0,
    RENDER_TRIM_FRAME = 1,
    RENDER_TRIM_ANIMATION = 2
} RenderTrimMode;

typedef enum RenderOutputKind {
    RENDER_OUTPUT_IMAGE = 0,
    RENDER_OUTPUT_GIF,
    RENDER_OUTPUT_VIDEO
} RenderOutputKind;

typedef enum RenderVideoCodec {
    RENDER_VIDEO_CODEC_H264 = 0,
    RENDER_VIDEO_CODEC_MPEG4,
    RENDER_VIDEO_CODEC_FFV1
} RenderVideoCodec;

typedef struct RenderCropRect {
    int x;
    int y;
    int width;
    int height;
    int valid;
} RenderCropRect;

typedef struct RenderOptions {
    int width;
    int height;
    float scale;
    int trim;
    int trim_padding;
    RenderCropRect crop;
    unsigned char alpha_threshold;
    PngCompressionPreset png_compression;
    int software;
    const char* hide_patterns[RENDER_HIDE_MAX];
    int hide_count;
} RenderOptions;

typedef struct {
    const char* input_dir;
    const char* output_dir;
    const char* animation;
    double start_seconds;
    double end_seconds;
    double fps;
    RenderOptions render;
    RenderTrimMode trim_mode;
    RenderOutputKind output;
    RenderVideoCodec codec;
    bool stills;
} DumpOptions;

#endif
