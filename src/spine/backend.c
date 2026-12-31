#include "spine/backend.h"

#include <limits.h>
#include <stddef.h>
#include <string.h>

#include <zf_log/zf_log.h>

#include "assets/atlas.h"
#include "assets/scan.h"
#include "assets/version.h"
#include "utils/display.h"
#include "utils/path.h"

extern const SpineBackend sp35_backend, sp36_backend, sp37_backend, sp38_backend;
extern const SpineBackend sp40_backend, sp41_backend, sp42_backend, sp43_backend;

static const SpineBackend* const backends[] = {
    &sp35_backend, &sp36_backend, &sp37_backend, &sp38_backend,
    &sp40_backend, &sp41_backend, &sp42_backend, &sp43_backend,
};

static const SpineBackend* select_backend(SpineFiles* files);
static void log_assets(const char* input_dir,
                       const AssetBundle* bundle,
                       const AtlasPageStats* stats);
static void print_plan(const DumpOptions* options,
                       const AssetBundle* bundle,
                       const AtlasPageStats* stats);
static void describe_animation(DisplayTable* plan, const DumpOptions* options);

static int process_assets(const char* input, const DumpOptions* options) {
    AssetBundle bundle = {};
    int result = -1;
    if (assets_scan(input, &bundle) != 0) {
        goto cleanup;
    }

    if (!bundle.skel_files.count || !bundle.atlas_files.count) {
        ZF_LOGE("Input must contain at least one skeleton (.skel or .json) and one .atlas file.");
        goto cleanup;
    }

    AtlasPageStats stats;
    result = atlas_validate(&bundle, &stats);
    log_assets(input, &bundle, &stats);
    if (options) {
        print_plan(options, &bundle, &stats);
    }

    for (size_t i = 0; i < bundle.skel_files.count; i++) {
        const char* skeleton = bundle.skel_files.items[i];
        SpineFiles files = {.skeleton = skeleton, .atlas = assets_atlas(&bundle, skeleton)};
        const SpineBackend* backend = select_backend(&files);
        if (!files.atlas || !backend) {
            result = -1;
            continue;
        }
        if (!options) {
            if (backend->inspect(&files) != 0) {
                result = -1;
            }
            continue;
        }

        char output[OUTPUT_PATH_SIZE];
        const char* relative = assets_relative(&bundle.skel_files, skeleton, input);
        if (!relative || path_join(options->output_dir, relative, output, sizeof(output)) != 0) {
            ZF_LOGE("Invalid output path for %s", skeleton);
            result = -1;
            continue;
        }
        output[assets_stem_length(output)] = '\0';
        DumpOptions job = *options;
        job.output_dir = output;
        if (backend->dump(&files, &job) != 0) {
            ZF_LOGE("Failed to dump %s", skeleton);
            result = -1;
        }
    }

cleanup:
    assets_free(&bundle);
    return result;
}

int spine_inspect(const char* input_dir) {
    return process_assets(input_dir, nullptr);
}

int spine_dump(const DumpOptions* options) {
    return process_assets(options->input_dir, options);
}

static const SpineBackend* select_backend(SpineFiles* files) {
    SpineVersion version;
    if (version_read(files->skeleton, &version) != 0) {
        ZF_LOGE("Could not detect Spine version from %s", files->skeleton);
        return nullptr;
    }
    files->json = version.json;

    for (size_t i = 0; i < ARRAY_LEN(backends); i++) {
        const SpineBackend* backend = backends[i];

        if (backend->major == version.major && backend->minor == version.minor) {
            ZF_LOGD("Using Spine runtime %d.%d for skeleton version %s", backend->major,
                    backend->minor, version.text);
            return backend;
        }
    }

    ZF_LOGE("Unsupported Spine skeleton version: %s", version.text);
    return nullptr;
}

static void log_assets(const char* input_dir,
                       const AssetBundle* bundle,
                       const AtlasPageStats* stats) {
    ZF_LOGD("Found %zu skeleton, %zu .atlas, %zu .png files under %s", bundle->skel_files.count,
            bundle->atlas_files.count, bundle->png_files.count, input_dir);
    ZF_LOGD("Atlas pages: %zu referenced, %zu found, %zu missing", stats->referenced, stats->found,
            stats->missing);

    for (size_t i = 0; i < bundle->skel_files.count; i++) {
        ZF_LOGD("Skel %s", bundle->skel_files.items[i]);
    }

    for (size_t i = 0; i < bundle->atlas_files.count; i++) {
        ZF_LOGD("Atlas %s", bundle->atlas_files.items[i]);
    }

    for (size_t i = 0; i < bundle->png_files.count; i++) {
        ZF_LOGD("Png %s", bundle->png_files.items[i]);
    }
}

static void print_plan(const DumpOptions* options,
                       const AssetBundle* bundle,
                       const AtlasPageStats* stats) {
    DisplayTable* plan = display_kv_create("Dump plan");

    display_kv_row(plan, "input", options->input_dir);
    display_kv_row(plan, "output", options->output_dir);
    display_kv_rowf(plan, "skeletons", "%zu", bundle->skel_files.count);
    display_kv_rowf(plan, "atlases", "%zu", bundle->atlas_files.count);
    display_kv_rowf(plan, "png pages", "%zu", bundle->png_files.count);
    display_kv_rowf(plan, "atlas refs", "%zu referenced, %zu found", stats->referenced,
                    stats->found);
    display_kv_row(plan, "mode", options->stills ? "expression stills" : "animation frames");
    display_kv_rowf(plan, "canvas", "%dx%d scale %.3f", options->render.width,
                    options->render.height, options->render.scale);
    display_kv_rowf(plan, "trim", "%s padding %d alpha >= %u",
                    options->render.trim ? "enabled" : "disabled", options->render.trim_padding,
                    (unsigned)options->render.alpha_threshold);

    const char* format_name = "image";

    if (options->output == RENDER_OUTPUT_GIF) {
        format_name = "gif";
    } else if (options->output == RENDER_OUTPUT_VIDEO) {
        format_name = "video";
    }

    display_kv_row(plan, "format", format_name);

    if (options->output == RENDER_OUTPUT_VIDEO) {
        const char* codec_name = "h264";

        if (options->codec == RENDER_VIDEO_CODEC_MPEG4) {
            codec_name = "mpeg4";
        } else if (options->codec == RENDER_VIDEO_CODEC_FFV1) {
            codec_name = "ffv1";
        }

        display_kv_row(plan, "codec", codec_name);
    }

    if (!options->stills) {
        describe_animation(plan, options);
    }

    display_kv_print(plan);
}

static void describe_animation(DisplayTable* plan, const DumpOptions* options) {
    display_kv_row(plan, "animation",
                   options->animation == NULL ? "<all animations>" : options->animation);
    display_kv_row(plan, "trim mode",
                   options->trim_mode == RENDER_TRIM_ANIMATION
                       ? "animation"
                       : (options->trim_mode == RENDER_TRIM_FRAME ? "frame" : "none"));
    display_kv_rowf(plan, "time", "%.3fs to %s", options->start_seconds,
                    options->end_seconds < 0.0 ? "<animation end>" : "custom end");

    if (options->end_seconds >= 0.0) {
        double duration = options->end_seconds - options->start_seconds;
        double intervals = duration * options->fps;

        if (intervals >= INT_MAX) {
            display_kv_row(plan, "frames", "limited by animation duration");
            return;
        }

        size_t frames = (size_t)intervals + 1;

        display_kv_rowf(plan, "end", "%.3fs", options->end_seconds);
        display_kv_rowf(plan, "frames", "%zu at %.3f fps", frames, options->fps);
    } else {
        display_kv_rowf(plan, "frames", "based on animation duration at %.3f fps", options->fps);
    }
}
