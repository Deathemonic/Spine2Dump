#include <stdio.h>
#include <string.h>

#include <zf_log/zf_log.h>

#include "output/png.h"
#include "render/cpu/renderer.h"
#include "spine/compat.h"
#include "spine/runtime.h"
#include "utils/display.h"
#include "utils/log.h"
#include "utils/path.h"

typedef struct {
    SpineSkeletonData* data;
    SpineSkin* skin;
    DisplayTable* table;
    int count;
} ExpressionList;

typedef struct {
    const ExportJob* job;
    SpineSkin* skin;
    int rendered;
} ExpressionDump;

static int is_expression_slot(const char* slot_name) {
    return strstr(slot_name, "Default") != NULL || strstr(slot_name, "default") != NULL ||
           strstr(slot_name, "Face") != NULL || strstr(slot_name, "face") != NULL ||
           strstr(slot_name, "Mouth") != NULL || strstr(slot_name, "mouth") != NULL ||
           strstr(slot_name, "Eye") != NULL || strstr(slot_name, "eye") != NULL;
}

static void list_expression(int slot_index,
                            const char* attachment_name,
                            SpineAttachment* attachment,
                            void* user) {
    (void)attachment;
    ExpressionList* context = user;
    const char* slot_name = slot_name_at(context->data, slot_index);
    if (is_expression_slot(slot_name)) {
        display_table_row(context->table, SKIN_NAME(context->skin), slot_name, attachment_name,
                          NULL);
        context->count++;
    }
}

static void dump_expression(int slot_index,
                            const char* attachment_name,
                            SpineAttachment* attachment,
                            void* user) {
    (void)attachment;
    ExpressionDump* context = user;
    const ExportJob* job = context->job;
    const char* slot_name = slot_name_at(job->data, slot_index);

    if (!is_expression_slot(slot_name)) {
        return;
    }

    SpineSkeleton* skeleton = SKELETON_CREATE(job->data);
    if (skeleton == NULL) {
        return;
    }

    SKELETON_SET_SKIN(skeleton, context->skin);
    SKELETON_SET_TO_SETUP_POSE(skeleton);
    SKELETON_SET_ATTACHMENT(skeleton, slot_name, attachment_name);

    char safe_slot[128];
    char safe_attachment[128];
    char file_name[320];
    char output_path[OUTPUT_PATH_SIZE];

    path_sanitize(slot_name, safe_slot, sizeof(safe_slot));
    path_sanitize(attachment_name, safe_attachment, sizeof(safe_attachment));

    snprintf(file_name, sizeof(file_name), "%s__%s.png", safe_slot, safe_attachment);

    RgbaImage image = {};
    int result = path_join(job->options->output_dir, file_name, output_path, sizeof(output_path));

    if (result == 0) {
        result = cpu_render(
            &(RenderInput){
                .skeleton = skeleton,
                .pages = job->pages,
                .options = &job->options->render,
            },
            &image);
    }

    if (result == 0) {
        result = png_write(&(PngOutput){
            .image = &image,
            .options = &job->options->render,
            .forced_crop = NULL,
            .output_path = output_path,
        });
    }

    rgba_image_free(&image);
    if (result == 0) {
        ZF_LOGD("Wrote %s", output_path);
        context->rendered++;
    }

    SKELETON_DISPOSE(skeleton);
}

void list_expressions(SpineSkeletonData* data) {
    DisplayTable* table = display_table_create("Expression candidates");
    display_table_header(table, "skin", "slot", "attachment", NULL);

    ExpressionList context = {
        .data = data,
        .skin = NULL,
        .table = table,
        .count = 0,
    };

    for (int i = 0; i < SKIN_COUNT(data); i++) {
        context.skin = SKIN_AT(data, i);
        spine_compat_visit_skin_entries(SKIN_AT(data, i), list_expression, &context);
    }

    if (context.count == 0) {
        display_table_row(table, "<none detected by slot-name heuristic>", "", "", NULL);
    }

    display_table_print(table);
}

int dump_expressions(const ExportJob* job) {
    SpineSkeletonData* data = job->data;
    ExpressionDump context = {.job = job};

    for (int i = 0; i < SKIN_COUNT(data); i++) {
        context.skin = SKIN_AT(data, i);
        spine_compat_visit_skin_entries(SKIN_AT(data, i), dump_expression, &context);
    }

    if (context.rendered == 0) {
        ZF_LOGW("No expression candidates were rendered.");
    } else {
        ZF_LOG_SUCCESS("Dumped %d expression still(s) to %s", context.rendered,
                       job->options->output_dir);
    }

    return context.rendered > 0 ? 0 : -1;
}
