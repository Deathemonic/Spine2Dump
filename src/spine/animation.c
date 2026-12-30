#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include <stdatomic.h>
#include <zf_log/zf_log.h>

#include "output/encoder.h"
#include "output/png.h"
#include "render/cpu/renderer.h"
#include "render/gpu/renderer.h"
#include "spine/compat.h"
#include "spine/runtime.h"
#include "utils/log.h"
#include "utils/path.h"

typedef struct {
    const ExportJob* job;
    SpineAnimation* animation;
    GpuBackend* backend;
    double end;
    int count;
    RenderCropRect crop;
} Clip;

static GpuBackend* try_gpu_init(const RenderOptions* options, const AtlasPages* pages) {
    if (options->software) {
        return NULL;
    }

    GpuBackend* backend = gpu_backend_init(options->width, options->height);

    if (backend == NULL) {
        ZF_LOGW("GPU init failed. Falling back to CPU renderer.");
        return NULL;
    }

    if (gpu_backend_upload_atlas(backend, pages) != 0) {
        ZF_LOGW("GPU atlas upload failed. Falling back to CPU renderer.");
        gpu_backend_shutdown(backend);
        return NULL;
    }

    return backend;
}

static SpineSkeleton* pose_at(SpineSkeletonData* data, SpineAnimation* animation, double time) {
    SpineSkeleton* skeleton = SKELETON_CREATE(data);

    if (skeleton == NULL) {
        return NULL;
    }

    if (DEFAULT_SKIN(data) != NULL) {
        SKELETON_SET_SKIN(skeleton, DEFAULT_SKIN(data));
    }

    SKELETON_SET_TO_SETUP_POSE(skeleton);
    spine_compat_animation_apply(animation, skeleton, 0.0f, (float)time, 0, 1.0f);

    return skeleton;
}

static int render_frame(const Clip* clip, int frame, RgbaImage* image) {
    const ExportJob* job = clip->job;
    const DumpOptions* options = job->options;
    double time = fmin(clip->end, options->start_seconds + frame / options->fps);
    SpineSkeleton* skeleton = pose_at(job->data, clip->animation, time);
    if (!skeleton) {
        return -1;
    }

    RenderInput request = {
        .skeleton = skeleton,
        .pages = job->pages,
        .options = &options->render,
    };
    int result = clip->backend ? gpu_render(clip->backend, &request, image)
                               : cpu_render(&request, image);
    SKELETON_DISPOSE(skeleton);
    return result;
}

static int measure_crop(Clip* clip) {
    const RenderOptions* render = &clip->job->options->render;
    for (int frame = 0; frame < clip->count; frame++) {
        RgbaImage image = {};
        if (render_frame(clip, frame, &image) != 0) {
            return -1;
        }

        RenderCropRect bounds = render_canvas_alpha_bounds(&image, render->alpha_threshold,
                                                           render->trim_padding);
        clip->crop = render_crop_union(clip->crop, bounds);
        rgba_image_free(&image);
    }

    return 0;
}

static void make_crop_size_even(RenderCropRect* crop, int canvas_width, int canvas_height) {
    if (crop == NULL || !crop->valid) {
        return;
    }

    if ((crop->width % 2) != 0) {
        if (crop->x + crop->width < canvas_width) {
            crop->width++;
        } else if (crop->x > 0) {
            crop->x--;
            crop->width++;
        }
    }

    if ((crop->height % 2) != 0) {
        if (crop->y + crop->height < canvas_height) {
            crop->height++;
        } else if (crop->y > 0) {
            crop->y--;
            crop->height++;
        }
    }
}

static SpineAnimation* find_animation(SpineSkeletonData* data, const char* name) {
    for (int i = 0; i < ANIMATION_COUNT(data); i++) {
        if (strcmp(ANIMATION_NAME(ANIMATION_AT(data, i)), name) == 0) {
            return ANIMATION_AT(data, i);
        }
    }
    return NULL;
}

static int write_media(const Clip* clip, const char* name) {
    const DumpOptions* options = clip->job->options;
    char filename[192];
    char path[OUTPUT_PATH_SIZE];

    snprintf(filename, sizeof(filename), "%s.%s", name, media_output_extension(options->output));

    if (path_join(clip->job->options->output_dir, filename, path, sizeof(path)) != 0) {
        ZF_LOGE("Media output path is too long: %s", name);
        return -1;
    }

    MediaEncodeRequest request = {
        .output_path = path,
        .fps = options->fps,
        .output = options->output,
        .codec = options->codec,
    };

    const RenderCropRect* crop = clip->crop.valid ? &clip->crop : nullptr;
    MediaEncoder* encoder = nullptr;
    int result = 0;

    for (int frame = 0; frame < clip->count && result == 0; frame++) {
        RgbaImage image = {};
        result = render_frame(clip, frame, &image);

        if (result != 0) {
            break;
        }

        RgbaImage cropped = {};
        const RgbaImage* output = render_canvas_select_output(&image, &options->render, crop,
                                                              &cropped);
        if (!encoder) {
            encoder = media_encoder_open(&request, output->width, output->height);
        }

        result = encoder ? media_encoder_write(encoder, output, frame) : -1;
        rgba_image_free(&cropped);
        rgba_image_free(&image);
    }

    if (encoder && media_encoder_close(encoder) != 0) {
        return -1;
    }

    return result;
}

static int write_frame(const Clip* clip, int frame, const char* dir) {
    char filename[64];
    char path[OUTPUT_PATH_SIZE];

    snprintf(filename, sizeof(filename), "frame_%05d.png", frame);

    if (path_join(dir, filename, path, sizeof(path)) != 0) {
        return -1;
    }

    RgbaImage image = {};
    if (render_frame(clip, frame, &image) != 0) {
        return -1;
    }

    int result = png_write(&(PngOutput){
        .image = &image,
        .options = &clip->job->options->render,
        .forced_crop = clip->crop.valid ? &clip->crop : nullptr,
        .output_path = path,
    });

    rgba_image_free(&image);
    return result;
}

static int write_frames(const Clip* clip, const char* name) {
    char dir[OUTPUT_PATH_SIZE];

    if (path_join(clip->job->options->output_dir, name, dir, sizeof(dir)) != 0) {
        ZF_LOGE("Animation output path is too long: %s", name);
        return -1;
    }

    path_make_dirs(dir);
    atomic_bool failed = false;

#pragma omp parallel for schedule(dynamic) if (!clip->backend)
    for (int frame = 0; frame < clip->count; frame++) {
        if (!failed && write_frame(clip, frame, dir) != 0) {
            failed = true;
        }
    }

    return failed ? -1 : 0;
}

static int export_clip(Clip* clip) {
    const DumpOptions* options = clip->job->options;
    bool media = options->output != RENDER_OUTPUT_IMAGE;

    if (options->trim_mode == RENDER_TRIM_ANIMATION || (media && options->render.trim)) {
        if (measure_crop(clip) != 0) {
            return -1;
        }
    }

    if (options->output == RENDER_OUTPUT_VIDEO) {
        make_crop_size_even(&clip->crop, options->render.width, options->render.height);
    }

    char name[128];
    path_sanitize(ANIMATION_NAME(clip->animation), name, sizeof(name));
    return media ? write_media(clip, name) : write_frames(clip, name);
}

static int dump_animation(const ExportJob* job, SpineAnimation* animation) {
    const DumpOptions* options = job->options;
    double start = options->start_seconds;
    double end = options->end_seconds >= 0.0 ? options->end_seconds : ANIMATION_DURATION(animation);

    if (start > ANIMATION_DURATION(animation)) {
        ZF_LOGW("Skipping %s: start %.3fs is past animation duration %.3fs",
                ANIMATION_NAME(animation), start, ANIMATION_DURATION(animation));
        return 0;
    }

    end = fmax(start, fmin(end, ANIMATION_DURATION(animation)));
    double intervals = (end - start) * options->fps;

    if (!isfinite(intervals) || intervals < 0 || intervals >= INT_MAX) {
        ZF_LOGE("Invalid frame count for %s", ANIMATION_NAME(animation));
        return -1;
    }

    Clip clip = {
        .job = job,
        .animation = animation,
        .end = end,
        .count = (int)intervals + 1,
    };

    if (options->output != RENDER_OUTPUT_IMAGE) {
        clip.backend = try_gpu_init(&options->render, job->pages);
    }

    ZF_LOGD("Dumping %s: %.3fs to %.3fs, %d frames", ANIMATION_NAME(animation), start, end,
            clip.count);

    int result = export_clip(&clip);

    gpu_backend_shutdown(clip.backend);
    return result;
}

int dump_animations(const ExportJob* job) {
    const DumpOptions* options = job->options;
    SpineSkeletonData* data = job->data;
    int dumped = 0;

    if (options->animation) {
        SpineAnimation* animation = find_animation(data, options->animation);
        if (!animation) {
            ZF_LOGE("Animation not found: %s", options->animation);
            return -1;
        }

        if (dump_animation(job, animation) != 0) {
            return -1;
        }

        dumped = 1;
    } else {
        for (int i = 0; i < ANIMATION_COUNT(data); i++) {
            if (dump_animation(job, ANIMATION_AT(data, i)) != 0) {
                return -1;
            }

            dumped++;
        }
    }

    ZF_LOG_SUCCESS("Dumped %d animation(s) to %s", dumped, options->output_dir);

    return 0;
}
