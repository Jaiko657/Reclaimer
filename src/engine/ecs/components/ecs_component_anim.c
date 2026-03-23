#include "engine/ecs/components/ecs_components_engine.h"

#include "engine/core/logger/logger.h"
#include "engine/utils/bump_alloc.h"

#include <string.h>
#include <stdlib.h>
#include <stdint.h>

ecs_component_t CMP_ANIM;
cmp_anim_t cmp_anim[ECS_MAX_ENTITIES];

// Animation data is flattened into a bump allocator so the per-frame systems
// touch a single contiguous memory region.
#ifndef ECS_ANIM_ARENA_BYTES
#define ECS_ANIM_ARENA_BYTES (128 * 1024)
#endif
static bump_alloc_t g_anim_arena;
static const size_t ANIM_ARENA_BYTES = ECS_ANIM_ARENA_BYTES;

typedef struct {
    uint64_t hash;
    int frame_w;
    int frame_h;
    int anim_count;
    uint32_t fps_bits;
    int total_frames;
    const int* frames_per_anim;
    const bool* loops_per_anim;
    const int* anim_offsets;
    const anim_frame_coord_t* frames;
} anim_def_entry_t;

static anim_def_entry_t* g_anim_defs = NULL;
static size_t g_anim_defs_count = 0;
static size_t g_anim_defs_cap = 0;
static bool g_anim_log_enabled = false;
static ecs_entity_t g_anim_log_target = { .idx = UINT32_MAX, .gen = 0 };

static uint64_t fnv1a64_update(uint64_t h, const void* data, size_t len)
{
    const uint8_t* p = (const uint8_t*)data;
    for (size_t i = 0; i < len; ++i) {
        h ^= (uint64_t)p[i];
        h *= 1099511628211ull;
    }
    return h;
}

static uint64_t anim_def_hash(
    int frame_w,
    int frame_h,
    int anim_count,
    uint32_t fps_bits,
    const int* frames_per_anim,
    const bool* loops_per_anim,
    const anim_frame_coord_t* frames,
    int frame_buffer_width)
{
    uint64_t h = 1469598103934665603ull;
    h = fnv1a64_update(h, &frame_w, sizeof(frame_w));
    h = fnv1a64_update(h, &frame_h, sizeof(frame_h));
    h = fnv1a64_update(h, &anim_count, sizeof(anim_count));
    h = fnv1a64_update(h, &fps_bits, sizeof(fps_bits));

    for (int anim = 0; anim < anim_count; ++anim) {
        int count = frames_per_anim ? frames_per_anim[anim] : 0;
        if (count < 0) count = 0;
        if (frame_buffer_width > 0 && count > frame_buffer_width) count = frame_buffer_width;

        h = fnv1a64_update(h, &count, sizeof(count));
        bool loop = !loops_per_anim || loops_per_anim[anim];
        h = fnv1a64_update(h, &loop, sizeof(loop));
        if (count > 0) {
            const anim_frame_coord_t* row = NULL;
            if (frames && frame_buffer_width > 0) row = frames + (size_t)anim * frame_buffer_width;
            if (row) {
                h = fnv1a64_update(h, row, (size_t)count * sizeof(anim_frame_coord_t));
            }
        }
    }
    return h;
}

static bool anim_def_equals(
    const anim_def_entry_t* e,
    int frame_w,
    int frame_h,
    int anim_count,
    uint32_t fps_bits,
    int total_frames,
    const int* frames_per_anim,
    const bool* loops_per_anim,
    const anim_frame_coord_t* frames,
    int frame_buffer_width)
{
    if (!e) return false;
    if (e->frame_w != frame_w || e->frame_h != frame_h) return false;
    if (e->anim_count != anim_count) return false;
    if (e->fps_bits != fps_bits) return false;
    if (e->total_frames != total_frames) return false;
    if (!e->frames_per_anim || !e->anim_offsets || (total_frames > 0 && !e->frames)) return false;

    for (int anim = 0; anim < anim_count; ++anim) {
        int count = frames_per_anim ? frames_per_anim[anim] : 0;
        if (count < 0) count = 0;
        if (frame_buffer_width > 0 && count > frame_buffer_width) count = frame_buffer_width;
        if (e->frames_per_anim[anim] != count) return false;
        bool loop = !loops_per_anim || loops_per_anim[anim];
        if (!e->loops_per_anim || e->loops_per_anim[anim] != loop) return false;

        if (count > 0) {
            int off = e->anim_offsets[anim];
            const anim_frame_coord_t* row = NULL;
            if (frames && frame_buffer_width > 0) row = frames + (size_t)anim * frame_buffer_width;
            if (!row) return false;
            if (memcmp(e->frames + off, row, (size_t)count * sizeof(anim_frame_coord_t)) != 0) {
                return false;
            }
        }
    }
    return true;
}

void ecs_component_anim_register(void)
{
    CMP_ANIM = ecs_component_register("ANIM");
}

void ecs_anim_reset_allocator(void)
{
    if (!g_anim_arena.data) {
        bump_init(&g_anim_arena, ANIM_ARENA_BYTES);
    }
    bump_reset(&g_anim_arena);
    g_anim_defs_count = 0;
}

void ecs_anim_shutdown_allocator(void)
{
    bump_free(&g_anim_arena);
    free(g_anim_defs);
    g_anim_defs = NULL;
    g_anim_defs_count = 0;
    g_anim_defs_cap = 0;
}

void cmp_add_anim_with_loop(
    ecs_entity_t e,
    int frame_w,
    int frame_h,
    int anim_count,
    const int* frames_per_anim,
    const bool* loops_per_anim,
    const anim_frame_coord_t* frames,
    int frame_buffer_width,
    float fps)
{
    if (!g_anim_arena.data) {
        if (!bump_init(&g_anim_arena, ANIM_ARENA_BYTES)) {
            LOGC(LOGCAT_ECS, LOG_LVL_ERROR, "anim: failed to init arena");
            return;
        }
    }

    int i = ent_index_checked(e);
    if (i < 0) return;

    cmp_anim_t* a = &cmp_anim[i];
    memset(a, 0, sizeof(*a));

    int use_anims = anim_count;
    if (use_anims > MAX_ANIMS) use_anims = MAX_ANIMS;
    if (use_anims < 0) use_anims = 0;

    int total_frames = 0;
    for (int anim = 0; anim < use_anims; ++anim) {
        int count = frames_per_anim ? frames_per_anim[anim] : 0;
        if (count < 0) count = 0;
        if (frame_buffer_width > 0 && count > frame_buffer_width) count = frame_buffer_width;
        total_frames += count;
    }

    uint32_t fps_bits = 0;
    memcpy(&fps_bits, &fps, sizeof(fps_bits));
    const uint64_t h = anim_def_hash(frame_w, frame_h, use_anims, fps_bits, frames_per_anim, loops_per_anim, frames, frame_buffer_width);
    for (size_t di = 0; di < g_anim_defs_count; ++di) {
        const anim_def_entry_t* def = &g_anim_defs[di];
        if (def->hash != h) continue;
        if (!anim_def_equals(def, frame_w, frame_h, use_anims, fps_bits, total_frames, frames_per_anim, loops_per_anim, frames, frame_buffer_width)) {
            continue;
        }

        a->frame_w = frame_w;
        a->frame_h = frame_h;
        a->anim_count = use_anims;
        a->frames_per_anim = def->frames_per_anim;
        a->loops_per_anim = def->loops_per_anim;
        a->anim_offsets = def->anim_offsets;
        a->frames = def->frames;
        a->current_anim = 0;
        a->frame_index = 0;
        a->current_time = 0.0f;
        a->frame_duration = (fps > 0.0f) ? (1.0f / fps) : 0.1f;
        ecs_mask[i] |= CMP_MASK(CMP_ANIM);
        return;
    }

    int* fp = bump_alloc_type(&g_anim_arena, int, (size_t)use_anims);
    bool* loops = bump_alloc_type(&g_anim_arena, bool, (size_t)use_anims);
    int* offs = bump_alloc_type(&g_anim_arena, int, (size_t)use_anims);
    anim_frame_coord_t* flat = bump_alloc_type(&g_anim_arena, anim_frame_coord_t, (size_t)total_frames);
    if (!fp || !loops || !offs || (total_frames > 0 && !flat)) {
        LOGC(LOGCAT_ECS, LOG_LVL_ERROR,
             "anim: arena out of space for %d anims (%d frames), capacity=%zu bytes",
             use_anims,
             total_frames,
             ANIM_ARENA_BYTES);
        return;
    }

    int acc = 0;
    for (int anim = 0; anim < use_anims; ++anim) {
        int count = frames_per_anim ? frames_per_anim[anim] : 0;
        if (count < 0) count = 0;
        if (frame_buffer_width > 0 && count > frame_buffer_width) count = frame_buffer_width;

        fp[anim] = count;
        loops[anim] = !loops_per_anim || loops_per_anim[anim];
        offs[anim] = acc;
        if (count > 0) {
            if (frames && frame_buffer_width > 0) {
                const anim_frame_coord_t* row = frames + (size_t)anim * frame_buffer_width;
                memcpy(flat + acc, row, (size_t)count * sizeof(anim_frame_coord_t));
            }
            acc += count;
        }
    }

    if (g_anim_defs_count >= g_anim_defs_cap) {
        size_t new_cap = (g_anim_defs_cap > 0) ? (g_anim_defs_cap * 2) : 32;
        anim_def_entry_t* p = (anim_def_entry_t*)realloc(g_anim_defs, new_cap * sizeof(*p));
        if (!p) {
            LOGC(LOGCAT_ECS, LOG_LVL_ERROR, "anim: failed to grow dedupe table");
            return;
        }
        g_anim_defs = p;
        g_anim_defs_cap = new_cap;
    }

    g_anim_defs[g_anim_defs_count++] = (anim_def_entry_t){
        .hash = h,
        .frame_w = frame_w,
        .frame_h = frame_h,
        .anim_count = use_anims,
        .fps_bits = fps_bits,
        .total_frames = total_frames,
        .frames_per_anim = fp,
        .loops_per_anim = loops,
        .anim_offsets = offs,
        .frames = flat,
    };

    a->frame_w = frame_w;
    a->frame_h = frame_h;
    a->anim_count = use_anims;
    a->frames_per_anim = fp;
    a->loops_per_anim = loops;
    a->anim_offsets = offs;
    a->frames = flat;
    a->current_anim = 0;
    a->frame_index = 0;
    a->current_time = 0.0f;
    a->frame_duration = (fps > 0.0f) ? (1.0f / fps) : 0.1f;
    ecs_mask[i] |= CMP_MASK(CMP_ANIM);
}

void cmp_add_anim(
    ecs_entity_t e,
    int frame_w,
    int frame_h,
    int anim_count,
    const int* frames_per_anim,
    const anim_frame_coord_t* frames,
    int frame_buffer_width,
    float fps)
{
    cmp_add_anim_with_loop(e, frame_w, frame_h, anim_count, frames_per_anim, NULL,
                           frames, frame_buffer_width, fps);
}

bool ecs_anim_set_by_name(ecs_entity_t e, const char* name)
{
    int i = ent_index_checked(e);
    if (i < 0) return false;
    if (!(ecs_mask[i] & CMP_MASK(CMP_ANIM))) return false;
    if (!name || !name[0]) return false;
    cmp_anim_t* a = &cmp_anim[i];
    const char* prev_name = "<none>";
    if (a->current_anim >= 0 && a->current_anim < a->anim_count) {
        prev_name = a->anim_names[a->current_anim];
    }

    /* Early exit if animation name is already set */
    if (a->current_anim >= 0 && a->current_anim < a->anim_count) {
        if (strncmp(a->anim_names[a->current_anim], name, ANIM_NAME_MAX) == 0) {
            return true;
        }
    }

    for (int anim = 0; anim < a->anim_count && anim < MAX_ANIMS; ++anim) {
        if (strncmp(a->anim_names[anim], name, ANIM_NAME_MAX) == 0) {
            a->current_anim = anim;
            a->frame_index = 0;
            a->current_time = 0.0f;
#if DEBUG_BUILD
            if (g_anim_log_enabled &&
                g_anim_log_target.idx == e.idx &&
                g_anim_log_target.gen == e.gen) {
                LOGC(LOGCAT_ECS, LOG_LVL_DEBUG,
                     "anim_change %u:%u \"%s\" -> \"%s\"",
                     e.idx, e.gen, prev_name, a->anim_names[anim]);
            }
#endif
            return true;
        }
    }
    return false;
}

void ecs_anim_set_names(ecs_entity_t e, int count, const char (*names)[ANIM_NAME_MAX])
{
    int i = ent_index_checked(e);
    if (i < 0 || !names || count <= 0) return;
    if (!(ecs_mask[i] & CMP_MASK(CMP_ANIM))) return;
    cmp_anim_t* a = &cmp_anim[i];
    int n = count < a->anim_count ? count : a->anim_count;
    if (n > MAX_ANIMS) n = MAX_ANIMS;
    for (int j = 0; j < n; ++j) {
        strncpy(a->anim_names[j], names[j], ANIM_NAME_MAX - 1);
        a->anim_names[j][ANIM_NAME_MAX - 1] = '\0';
    }
}

void ecs_anim_debug_set_log_target(ecs_entity_t e, bool enabled)
{
    g_anim_log_enabled = enabled;
    if (enabled) {
        g_anim_log_target = e;
    } else {
        g_anim_log_target = (ecs_entity_t){ .idx = UINT32_MAX, .gen = 0 };
    }
}

bool ecs_anim_debug_get_log_target(ecs_entity_t* out_e)
{
    if (out_e) *out_e = g_anim_log_target;
    return g_anim_log_enabled;
}
