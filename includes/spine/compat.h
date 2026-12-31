#ifndef SPINE2DUMP_SPINE_COMPAT_H
#define SPINE2DUMP_SPINE_COMPAT_H

#include <stddef.h>

#ifndef RUNTIME_MAJOR
    #define RUNTIME_MAJOR 4
#endif
#ifndef RUNTIME_MINOR
    #define RUNTIME_MINOR 2
#endif

#define RUNTIME_AT_LEAST(major, minor)                                                             \
    (RUNTIME_MAJOR > (major) || (RUNTIME_MAJOR == (major) && RUNTIME_MINOR >= (minor)))

#if RUNTIME_AT_LEAST(4, 3)
    #include <spine-c/include/spine-c.h>

typedef spine_skeleton_wrapper SpineSkeleton;
typedef spine_skeleton_data_wrapper SpineSkeletonData;
typedef spine_animation_wrapper SpineAnimation;
typedef spine_skin_wrapper SpineSkin;
typedef spine_attachment_wrapper SpineAttachment;
typedef spine_atlas_wrapper SpineAtlas;
typedef spine_skeleton_binary_wrapper SpineSkeletonBinary;
typedef spine_skeleton_json_wrapper SpineSkeletonJson;

    #define SKELETON_CREATE spine_skeleton_create
    #define SKELETON_DISPOSE spine_skeleton_dispose
    #define SKELETON_SET_SKIN spine_skeleton_set_skin_2
    #define SKELETON_SET_TO_SETUP_POSE spine_skeleton_setup_pose
    #define SKELETON_SET_ATTACHMENT spine_skeleton_set_attachment
    #define SKELETON_DATA_DISPOSE spine_skeleton_data_dispose
    #define SKELETON_BINARY_CREATE spine_skeleton_binary_create
    #define SKELETON_BINARY_DISPOSE spine_skeleton_binary_dispose
    #define SKELETON_BINARY_READ_SKELETON_DATA_FILE spine_skeleton_binary_read_skeleton_data_file
    #define SKELETON_BINARY_ERROR spine_skeleton_binary_get_error
    #define SKELETON_JSON_CREATE spine_skeleton_json_create
    #define SKELETON_JSON_DISPOSE spine_skeleton_json_dispose
    #define SKELETON_JSON_READ_SKELETON_DATA spine_skeleton_json_read_skeleton_data
    #define SKELETON_JSON_ERROR spine_skeleton_json_get_error
    #define ATLAS_DISPOSE spine_atlas_dispose

    #define ANIMATION_COUNT(d)                                                                     \
        ((int)spine_array_animation_size(spine_skeleton_data_get_animations(d)))
    #define ANIMATION_AT(d, i)                                                                     \
        spine_array_animation_buffer(spine_skeleton_data_get_animations(d))[i]
    #define ANIMATION_NAME spine_animation_get_name
    #define ANIMATION_DURATION spine_animation_get_duration
    #define SKIN_COUNT(d) ((int)spine_array_skin_size(spine_skeleton_data_get_skins(d)))
    #define SKIN_AT(d, i) spine_array_skin_buffer(spine_skeleton_data_get_skins(d))[i]
    #define SKIN_NAME spine_skin_get_name
    #define DEFAULT_SKIN spine_skeleton_data_get_default_skin
    #define SLOT_COUNT(d) ((int)spine_array_slot_data_size(spine_skeleton_data_get_slots(d)))
    #define BONE_COUNT(d) ((int)spine_array_bone_data_size(spine_skeleton_data_get_bones(d)))
    #define SKELETON_VERSION spine_skeleton_data_get_version
    #define SKELETON_WIDTH spine_skeleton_data_get_width
    #define SKELETON_HEIGHT spine_skeleton_data_get_height
    #define SKELETON_X spine_skeleton_data_get_x
    #define SKELETON_Y spine_skeleton_data_get_y
#else
    #include <spine/Animation.h>
    #include <spine/Atlas.h>
    #include <spine/MeshAttachment.h>
    #include <spine/RegionAttachment.h>
    #include <spine/Skeleton.h>
    #include <spine/SkeletonBinary.h>
    #include <spine/SkeletonData.h>
    #include <spine/SkeletonJson.h>
    #include <spine/Skin.h>
    #include <spine/Slot.h>

typedef spSkeleton SpineSkeleton;
typedef spSkeletonData SpineSkeletonData;
typedef spAnimation SpineAnimation;
typedef spSkin SpineSkin;
typedef spAttachment SpineAttachment;
typedef spAtlas SpineAtlas;
typedef spSkeletonBinary SpineSkeletonBinary;
typedef spSkeletonJson SpineSkeletonJson;

    #define SKELETON_CREATE spSkeleton_create
    #define SKELETON_DISPOSE spSkeleton_dispose
    #define SKELETON_SET_SKIN spSkeleton_setSkin
    #define SKELETON_SET_TO_SETUP_POSE spSkeleton_setToSetupPose
    #define SKELETON_SET_ATTACHMENT spSkeleton_setAttachment
    #define SKELETON_DATA_DISPOSE spSkeletonData_dispose
    #define SKELETON_BINARY_CREATE spSkeletonBinary_create
    #define SKELETON_BINARY_DISPOSE spSkeletonBinary_dispose
    #define SKELETON_BINARY_READ_SKELETON_DATA_FILE spSkeletonBinary_readSkeletonDataFile
    #define SKELETON_BINARY_ERROR(b) ((b)->error)
    #define SKELETON_JSON_CREATE spSkeletonJson_create
    #define SKELETON_JSON_DISPOSE spSkeletonJson_dispose
    #define SKELETON_JSON_READ_SKELETON_DATA spSkeletonJson_readSkeletonData
    #define SKELETON_JSON_ERROR(j) ((j)->error)
    #define ATLAS_DISPOSE spAtlas_dispose

    #if RUNTIME_AT_LEAST(4, 2)
        #define SKELETON_X(d) ((d)->x)
        #define SKELETON_Y(d) ((d)->y)
    #else
        #define SKELETON_X(d) 0.0f
        #define SKELETON_Y(d) 0.0f
    #endif

    #define ANIMATION_COUNT(d) ((d)->animationsCount)
    #define ANIMATION_AT(d, i) ((d)->animations[i])
    #define ANIMATION_NAME(a) ((a)->name)
    #define ANIMATION_DURATION(a) ((a)->duration)
    #define SKIN_COUNT(d) ((d)->skinsCount)
    #define SKIN_AT(d, i) ((d)->skins[i])
    #define SKIN_NAME(s) ((s)->name)
    #define DEFAULT_SKIN(d) ((d)->defaultSkin)
    #define SLOT_COUNT(d) ((d)->slotsCount)
    #define BONE_COUNT(d) ((d)->bonesCount)
    #define SKELETON_VERSION(d) ((d)->version)
    #define SKELETON_WIDTH(d) ((d)->width)
    #define SKELETON_HEIGHT(d) ((d)->height)
#endif

typedef void (*SpineSkinEntryVisitor)(int slot_index,
                                      const char* attachment_name,
                                      SpineAttachment* attachment,
                                      void* user);

#if RUNTIME_AT_LEAST(4, 3)
static inline void spine_compat_visit_skin_entries(SpineSkin* skin,
                                                   SpineSkinEntryVisitor visitor,
                                                   void* user) {
    spine_skin_entries entries = spine_skin_get_entries(skin);
    int count = spine_skin_entries_get_num_entries(entries);
    for (int i = 0; i < count; i++) {
        spine_skin_entry entry = spine_skin_entries_get_entry(entries, i);
        visitor(spine_skin_entry_get_slot_index(entry), spine_skin_entry_get_name(entry),
                spine_skin_entry_get_attachment(entry), user);
    }
    spine_skin_entries_dispose(entries);
}

static inline void spine_compat_skeleton_update_world_transform(SpineSkeleton* skeleton) {
    spine_skeleton_update_world_transform(skeleton, SPINE_PHYSICS_UPDATE);
}
#else
static inline void spine_compat_visit_skin_entries(const SpineSkin* skin,
                                                   SpineSkinEntryVisitor visitor,
                                                   void* user) {
    #if RUNTIME_AT_LEAST(3, 8)
    spSkinEntry* entry = spSkin_getAttachments(skin);
    while (entry != NULL) {
        visitor(entry->slotIndex, entry->name, entry->attachment, user);
        entry = entry->next;
    }
    #else
    const _spSkin* internal = (const _spSkin*)skin;
    for (const _Entry* entry = internal->entries; entry != NULL; entry = entry->next) {
        visitor(entry->slotIndex, entry->name, entry->attachment, user);
    }
    #endif
}

static inline void spine_compat_skeleton_update_world_transform(SpineSkeleton* skeleton) {
    #if RUNTIME_AT_LEAST(4, 2)
    spSkeleton_updateWorldTransform(skeleton, SP_PHYSICS_UPDATE);
    #else
    spSkeleton_updateWorldTransform(skeleton);
    #endif
}

static inline void spine_compat_region_compute_world_vertices(spRegionAttachment* attachment,
                                                              spSlot* slot,
                                                              float* vertices,
                                                              int offset,
                                                              int stride) {
    #if RUNTIME_AT_LEAST(4, 1)
    spRegionAttachment_computeWorldVertices(attachment, slot, vertices, offset, stride);
    #else
    spRegionAttachment_computeWorldVertices(attachment, slot->bone, vertices, offset, stride);
    #endif
}

static inline spAtlasRegion* spine_compat_region_atlas_region(spRegionAttachment* attachment) {
    #if RUNTIME_AT_LEAST(4, 1)
    return (spAtlasRegion*)attachment->region;
    #else
    return (spAtlasRegion*)attachment->rendererObject;
    #endif
}

static inline spAtlasRegion* spine_compat_mesh_atlas_region(spMeshAttachment* attachment) {
    #if RUNTIME_AT_LEAST(4, 1)
    return (spAtlasRegion*)attachment->region;
    #else
    return (spAtlasRegion*)attachment->rendererObject;
    #endif
}

#endif

static inline void spine_compat_animation_apply(SpineAnimation* animation,
                                                SpineSkeleton* skeleton,
                                                float last_time,
                                                float time,
                                                int loop,
                                                float alpha) {
#if RUNTIME_AT_LEAST(4, 3)
    spine_animation_apply(animation, skeleton, last_time, time, loop != 0, nullptr, alpha,
                          SPINE_MIX_FROM_CURRENT, false, false, false);
#elif RUNTIME_AT_LEAST(3, 7)
    spAnimation_apply(animation, skeleton, last_time, time, loop, NULL, NULL, alpha,
                      SP_MIX_BLEND_REPLACE, SP_MIX_DIRECTION_IN);
#else
    spAnimation_apply(animation, skeleton, last_time, time, loop, NULL, NULL, alpha,
                      SP_MIX_POSE_CURRENT, SP_MIX_DIRECTION_IN);
#endif
}

#endif
