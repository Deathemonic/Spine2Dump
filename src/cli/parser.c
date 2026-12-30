#include "cli/parser.h"

#include <errno.h>
#include <float.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <argtable3.h>
#include <zf_log/zf_log.h>

#include "cli/args.h"
#include "shared/constants.h"

static int parse_crop(const char* value, RenderCropRect* crop);
static int validate_crop(const RenderOptions* options);

static int parse_render(const DumpArgs* args, RenderOptions* options) {
    *options = (RenderOptions){
        .width = 1024,
        .height = 1024,
        .scale = 1.0f,
        .alpha_threshold = 1,
        .png_compression = PNG_COMPRESSION_BALANCED,
    };

    if (args->size->count) {
        options->width = options->height = args->size->ival[0];
    }

    if (args->width->count) {
        options->width = args->width->ival[0];
    }

    if (args->height->count) {
        options->height = args->height->ival[0];
    }

    if (args->scale->count) {
        double scale = args->scale->dval[0];
        if (!isfinite(scale) || scale <= 0 || scale > FLT_MAX) {
            ZF_LOGE("Invalid scale.");
            return -1;
        }

        options->scale = (float)scale;
    }

    options->trim = args->trim->count > 0;
    if (args->trim_padding->count) {
        options->trim_padding = args->trim_padding->ival[0];
    }

    if (args->alpha_threshold->count) {
        int threshold = args->alpha_threshold->ival[0];
        if (threshold < 0 || threshold > UCHAR_MAX) {
            ZF_LOGE("Invalid alpha threshold.");
            return -1;
        }

        options->alpha_threshold = (unsigned char)threshold;
    }

    if (parse_crop(args->crop->count ? args->crop->sval[0] : NULL, &options->crop) != 0) {
        return -1;
    }

    if (options->width <= 0 || options->height <= 0 || options->scale <= 0.0f ||
        options->trim_padding < 0) {
        ZF_LOGE("Invalid render size/scale/trim options.");
        return -1;
    }

    return 0;
}

static int parse_crop_value(const char** cursor, int* out, char separator) {
    char* end = NULL;
    errno = 0;
    long value = strtol(*cursor, &end, 10);

    if (end == *cursor || errno != 0 || value < INT_MIN || value > INT_MAX || *end != separator) {
        return -1;
    }

    *out = (int)value;
    *cursor = end + (separator != '\0');

    return 0;
}

static int parse_crop(const char* value, RenderCropRect* crop) {
    *crop = (RenderCropRect){};
    if (value == NULL) {
        return 0;
    }

    const char* cursor = value;
    RenderCropRect parsed = {};

    if (parse_crop_value(&cursor, &parsed.x, ',') != 0 ||
        parse_crop_value(&cursor, &parsed.y, ',') != 0 ||
        parse_crop_value(&cursor, &parsed.width, ',') != 0 ||
        parse_crop_value(&cursor, &parsed.height, '\0') != 0) {
        ZF_LOGE("Invalid crop rectangle: %s", value);
        return -1;
    }

    parsed.valid = 1;
    *crop = parsed;

    return 0;
}

static int validate_crop(const RenderOptions* options) {
    if (!options->crop.valid) {
        return 0;
    }

    if (options->crop.x < 0 || options->crop.y < 0 || options->crop.width <= 0 ||
        options->crop.height <= 0 || options->crop.x > options->width - options->crop.width ||
        options->crop.y > options->height - options->crop.height) {
        ZF_LOGE("Invalid crop rectangle.");
        return -1;
    }

    return 0;
}

static int read_hide_patterns(struct arg_str* hide, RenderOptions* options) {
    options->hide_count = hide->count;
    for (int i = 0; i < hide->count; i++) {
        const char* pattern = hide->sval[i];
        if (pattern == NULL || pattern[0] == '\0') {
            ZF_LOGE("Invalid hide pattern.");
            return -1;
        }
        options->hide_patterns[i] = pattern;
    }
    return 0;
}

static int parse_trim_mode(const char* value, RenderTrimMode* trim_mode) {
    if (value == NULL || strcmp(value, "none") == 0) {
        *trim_mode = RENDER_TRIM_NONE;
        return 0;
    }

    if (strcmp(value, "frame") == 0) {
        *trim_mode = RENDER_TRIM_FRAME;
        return 0;
    }

    if (strcmp(value, "animation") == 0) {
        *trim_mode = RENDER_TRIM_ANIMATION;
        return 0;
    }

    ZF_LOGE("Invalid trim mode: %s", value);

    return -1;
}

static int parse_compression(const char* value, PngCompressionPreset* preset) {
    if (value == NULL || strcmp(value, "balanced") == 0) {
        *preset = PNG_COMPRESSION_BALANCED;
        return 0;
    }

    if (strcmp(value, "fast") == 0) {
        *preset = PNG_COMPRESSION_FAST;
        return 0;
    }

    if (strcmp(value, "small") == 0) {
        *preset = PNG_COMPRESSION_SMALL;
        return 0;
    }

    ZF_LOGE("Invalid compression preset: %s", value);

    return -1;
}

static int parse_output(const char* value, RenderOutputKind* output) {
    if (value == NULL || strcmp(value, "image") == 0) {
        *output = RENDER_OUTPUT_IMAGE;
        return 0;
    }

    if (strcmp(value, "gif") == 0) {
        *output = RENDER_OUTPUT_GIF;
        return 0;
    }

    if (strcmp(value, "video") == 0) {
        *output = RENDER_OUTPUT_VIDEO;
        return 0;
    }

    ZF_LOGE("Invalid output format: %s", value);

    return -1;
}

static int parse_codec(const char* value, RenderVideoCodec* codec) {
    if (value == NULL || strcmp(value, "h264") == 0) {
        *codec = RENDER_VIDEO_CODEC_H264;
        return 0;
    }

    if (strcmp(value, "mpeg4") == 0) {
        *codec = RENDER_VIDEO_CODEC_MPEG4;
        return 0;
    }

    if (strcmp(value, "ffv1") == 0) {
        *codec = RENDER_VIDEO_CODEC_FFV1;
        return 0;
    }

    ZF_LOGE("Invalid video codec: %s", value);

    return -1;
}

static void print_argtable_help(const char* progname, void** argtable) {
    printf("Usage: %s", progname);
    arg_print_syntax(stdout, argtable, "\n\n");
    arg_print_glossary(stdout, argtable, "  %-28s %s\n");
}

static CliParseResult parse_result(int errors,
                                   const char* name,
                                   void** table,
                                   const struct arg_lit* help,
                                   struct arg_end* end) {
    if (help->count) {
        print_argtable_help(name, table);
        return CLI_PARSE_HELP;
    }

    if (errors) {
        arg_print_errors(stderr, end, "spine2dump");
        return CLI_PARSE_ERROR;
    }

    return CLI_PARSE_OK;
}

static CliParseResult read_dump(const DumpArgs* args, DumpOptions* options) {
    *options = (DumpOptions){
        .input_dir = args->input->filename[0],
        .output_dir = args->output->filename[0],
        .animation = args->animation->count > 0 ? args->animation->sval[0] : NULL,
        .start_seconds = args->start->count > 0 ? args->start->dval[0] : 0.0,
        .end_seconds = args->end_time->count > 0 ? args->end_time->dval[0] : -1.0,
        .fps = args->fps->count > 0 ? args->fps->dval[0] : 30.0,
        .trim_mode = RENDER_TRIM_NONE,
        .output = RENDER_OUTPUT_IMAGE,
        .codec = RENDER_VIDEO_CODEC_H264,
        .stills = args->stills->count > 0,
    };

    if (parse_render(args, &options->render) != 0 ||
        read_hide_patterns(args->hide, &options->render) != 0 ||
        parse_trim_mode(args->trim_mode->count > 0 ? args->trim_mode->sval[0] : NULL,
                        &options->trim_mode) != 0 ||
        validate_crop(&options->render) != 0 ||
        parse_compression(args->compression->count > 0 ? args->compression->sval[0] : NULL,
                          &options->render.png_compression) != 0 ||
        parse_output(args->format->count > 0 ? args->format->sval[0] : NULL, &options->output) !=
            0 ||
        parse_codec(args->codec->count > 0 ? args->codec->sval[0] : NULL, &options->codec) != 0) {
        return CLI_PARSE_ERROR;
    }

    options->render.software = args->software->count > 0;

    if (options->render.crop.valid &&
        (args->trim->count > 0 || options->trim_mode != RENDER_TRIM_NONE)) {
        ZF_LOGE("Manual crop cannot be combined with trim options.");
        return CLI_PARSE_ERROR;
    }

    if (options->trim_mode != RENDER_TRIM_NONE) {
        options->render.trim = 1;
    }

    if (!isfinite(options->start_seconds) || !isfinite(options->end_seconds) ||
        !isfinite(options->fps) || options->start_seconds < 0.0 || options->fps <= 0.0 ||
        (options->end_seconds >= 0.0 && options->end_seconds < options->start_seconds)) {
        ZF_LOGE("Invalid time/fps options.");
        return CLI_PARSE_ERROR;
    }

    if (options->stills && options->output != RENDER_OUTPUT_IMAGE) {
        ZF_LOGE("Media formats are only supported for animation dumps.");
        return CLI_PARSE_ERROR;
    }

    if (args->codec->count > 0 && options->output != RENDER_OUTPUT_VIDEO) {
        ZF_LOGE("Video codec can only be used with --format video.");
        return CLI_PARSE_ERROR;
    }

    return CLI_PARSE_OK;
}

bool cli_verbose(int argc, char** argv) {
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-v") == 0 || strcmp(argv[i], "--verbose") == 0) {
            return true;
        }
    }
    return false;
}

void cli_print_root_help(void) {
    RootArgs args = cli_root_args();
    print_argtable_help("spine2dump", args.table);
    arg_freetable(args.table, ARRAY_LEN(args.table));
}

CliParseResult cli_parse_inspect(int argc, char** argv, const char** input_dir) {
    InspectArgs args = cli_inspect_args();
    int errors = arg_parse(argc, argv, args.table);
    CliParseResult result = parse_result(errors, argv[0], args.table, args.help, args.end);
    if (result == CLI_PARSE_OK) {
        *input_dir = args.input->filename[0];
    }

    arg_freetable(args.table, ARRAY_LEN(args.table));
    return result;
}

CliParseResult cli_parse_dump(int argc, char** argv, DumpOptions* options) {
    DumpArgs args = cli_dump_args();
    int errors = arg_parse(argc, argv, args.table);
    CliParseResult result = parse_result(errors, argv[0], args.table, args.help, args.end);
    if (result == CLI_PARSE_OK) {
        result = read_dump(&args, options);
    }

    arg_freetable(args.table, ARRAY_LEN(args.table));
    return result;
}
