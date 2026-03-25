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
enum { ANIM_NAME_LOOKUP_CAP = MAX_ANIMS * 2 };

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
    const char (*anim_names)[ANIM_NAME_MAX];
    int anim_name_count;
    const uint64_t* anim_name_hashes;
    const uint8_t* anim_name_indices;
} anim_def_entry_t;

static anim_def_entry_t* g_anim_defs = NULL;
static size_t g_anim_defs_count = 0;
static size_t g_anim_defs_cap = 0;
#if DEBUG_BUILD
static bool g_anim_log_enabled = false;
static ecs_entity_t g_anim_log_target = { .idx = UINT32_MAX, .gen = 0 };
#endif

//simple hash functions
static uint64_t fnv1a64_update(uint64_t h, const void* data, size_t len)
{
    const uint8_t* p = (const uint8_t*)data;
    for (size_t i = 0; i < len; ++i) {
        h ^= (uint64_t)p[i];
        h *= 1099511628211ull;
    }
    return h;
}
static uint64_t fnv1a64_str_local(const char* s)
{
    uint64_t h = 1469598103934665603ull;
    if (!s) return h;
    while (*s) {
        h ^= (uint64_t)(uint8_t)*s++;
        h *= 1099511628211ull;
    }
    return h;
}
static size_t local_strnlen_anim(const char* s, size_t max_len)
{
    size_t n = 0;
    if (!s) return 0;
    while (n < max_len && s[n]) ++n;
    return n;
}

static uint64_t anim_def_hash(
    int frame_w,
    int frame_h,
    int anim_count,
    uint32_t fps_bits,
    const int* frames_per_anim,
    const bool* loops_per_anim,
    const anim_frame_coord_t* frames,
    int frame_buffer_width,
    const char (*anim_names)[ANIM_NAME_MAX])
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
        const char* name = (anim_names && anim < anim_count) ? anim_names[anim] : "";
        h = fnv1a64_update(h, name, local_strnlen_anim(name, ANIM_NAME_MAX));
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
    int frame_buffer_width,
    const char (*anim_names)[ANIM_NAME_MAX])
{
    if (!e) return false;
    if (e->frame_w != frame_w || e->frame_h != frame_h) return false;
    if (e->anim_count != anim_count) return false;
    if (e->fps_bits != fps_bits) return false;
    if (e->total_frames != total_frames) return false;
    if (!e->frames_per_anim || !e->anim_offsets || (total_frames > 0 && !e->frames)) return false;
    if (e->anim_name_count != anim_count) return false;

    for (int anim = 0; anim < anim_count; ++anim) {
        int count = frames_per_anim ? frames_per_anim[anim] : 0;
        if (count < 0) count = 0;
        if (frame_buffer_width > 0 && count > frame_buffer_width) count = frame_buffer_width;
        if (e->frames_per_anim[anim] != count) return false;
        bool loop = !loops_per_anim || loops_per_anim[anim];
        if (!e->loops_per_anim || e->loops_per_anim[anim] != loop) return false;
        const char* in_name = (anim_names && anim < anim_count) ? anim_names[anim] : "";
        const char* def_name = (e->anim_names && anim < e->anim_name_count) ? e->anim_names[anim] : "";
        if (strncmp(def_name, in_name, ANIM_NAME_MAX) != 0) return false;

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

// Allocates hash/index lookup tables for def from the arena and populates them.
static void anim_name_lookup_build(anim_def_entry_t* def)
{
    if (!def) return;

    uint64_t* hashes  = bump_alloc_type(&g_anim_arena, uint64_t, ANIM_NAME_LOOKUP_CAP);
    uint8_t*  indices = bump_alloc_type(&g_anim_arena, uint8_t,  ANIM_NAME_LOOKUP_CAP);
    if (!hashes || !indices) {
        LOGC(LOGCAT_ECS, LOG_LVL_FATAL,
             "anim: arena exhausted building name lookup (cap=%zu bytes) -- "
             "increase ECS_ANIM_ARENA_BYTES",
             ANIM_ARENA_BYTES);
        def->anim_name_hashes  = NULL;
        def->anim_name_indices = NULL;
        return;
    }

    for (int i = 0; i < ANIM_NAME_LOOKUP_CAP; ++i) {
        hashes[i]  = 0;
        indices[i] = UINT8_MAX;
    }

    if (def->anim_names && def->anim_name_count > 0) {
        for (int anim = 0; anim < def->anim_name_count; ++anim) {
            uint64_t h = fnv1a64_str_local(def->anim_names[anim]);
            int slot = (int)(h % (uint64_t)ANIM_NAME_LOOKUP_CAP);
            for (int probe = 0; probe < ANIM_NAME_LOOKUP_CAP; ++probe) {
                int idx = (slot + probe) % ANIM_NAME_LOOKUP_CAP;
                if (indices[idx] == UINT8_MAX) {
                    hashes[idx]  = h;
                    indices[idx] = (uint8_t)anim;
                    break;
                }
            }
        }
    }

    def->anim_name_hashes  = hashes;
    def->anim_name_indices = indices;
}

static int anim_name_lookup_find(
    const cmp_anim_t* a,
    const char* name,
    uint64_t name_hash)
{
    if (!a || !name || !a->anim_names || !a->anim_name_indices || !a->anim_name_hashes ||
        a->anim_name_lookup_cap <= 0) {
        return -1;
    }

    int cap = a->anim_name_lookup_cap;
    int slot = (int)(name_hash % (uint64_t)cap);
    for (int probe = 0; probe < cap; ++probe) {
        int idx = (slot + probe) % cap;
        uint8_t anim_idx = a->anim_name_indices[idx];
        if (anim_idx == UINT8_MAX) {
            return -1;
        }
        if (a->anim_name_hashes[idx] != name_hash) {
            continue;
        }
        if ((int)anim_idx >= a->anim_name_count || (int)anim_idx >= a->anim_count) {
            continue;
        }
        if (strncmp(a->anim_names[anim_idx], name, ANIM_NAME_MAX) == 0) {
            return (int)anim_idx;
        }
    }
    return -1;
}

static void anim_assign_from_def(cmp_anim_t* a, const anim_def_entry_t* def, float fps)
{
    if (!a || !def) return;
    a->frame_w = def->frame_w;
    a->frame_h = def->frame_h;
    a->anim_count = def->anim_count;
    a->frames_per_anim = def->frames_per_anim;
    a->loops_per_anim = def->loops_per_anim;
    a->anim_offsets = def->anim_offsets;
    a->frames = def->frames;
    a->anim_names = def->anim_names;
    a->anim_name_count = def->anim_name_count;
    a->anim_name_hashes = def->anim_name_hashes;
    a->anim_name_indices = def->anim_name_indices;
    a->anim_name_lookup_cap = ANIM_NAME_LOOKUP_CAP;
    a->current_anim = 0;
    a->frame_index = 0;
    a->current_time = 0.0f;
    a->frame_duration = (fps > 0.0f) ? (1.0f / fps) : 0.1f;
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

void cmp_add_anim(
    ecs_entity_t e,
    int frame_w,
    int frame_h,
    int anim_count,
    const int* frames_per_anim,
    const bool* loops_per_anim,
    const anim_frame_coord_t* frames,
    int frame_buffer_width,
    float fps,
    const char (*anim_names)[ANIM_NAME_MAX])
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

    // Try reuse existing anim definition
    const uint64_t h = anim_def_hash(
        frame_w, frame_h, use_anims, fps_bits,
        frames_per_anim, loops_per_anim, frames, frame_buffer_width, anim_names);
    for (size_t di = 0; di < g_anim_defs_count; ++di) {
        const anim_def_entry_t* def = &g_anim_defs[di];
        if (def->hash != h) continue;
        //hash same, so check fully equal
        if (!anim_def_equals(
                def, frame_w, frame_h, use_anims, fps_bits, total_frames,
                frames_per_anim, loops_per_anim, frames, frame_buffer_width, anim_names)) {
            continue;
        }
        //duplicate animation so reuse def
        anim_assign_from_def(a, def, fps);
        ecs_mask[i] |= CMP_MASK(CMP_ANIM);
        return;
    }

    // Step 2: no match, allocate and flatten this animation definition into arena memory.
    int* fp = bump_alloc_type(&g_anim_arena, int, (size_t)use_anims);
    bool* loops = bump_alloc_type(&g_anim_arena, bool, (size_t)use_anims);
    int* offs = bump_alloc_type(&g_anim_arena, int, (size_t)use_anims);
    anim_frame_coord_t* flat = bump_alloc_type(&g_anim_arena, anim_frame_coord_t, (size_t)total_frames);
    char* names_flat = bump_alloc_type(&g_anim_arena, char, (size_t)use_anims * ANIM_NAME_MAX);
    if (!fp || !loops || !offs || (total_frames > 0 && !flat) || !names_flat) {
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

        char* dst_name = names_flat + ((size_t)anim * ANIM_NAME_MAX);
        if (anim_names && anim < use_anims) {
            strncpy(dst_name, anim_names[anim], ANIM_NAME_MAX - 1);
            dst_name[ANIM_NAME_MAX - 1] = '\0';
        } else {
            dst_name[0] = '\0';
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

    // Step 3: register the new shared definition and build its name lookup table.
    anim_def_entry_t* new_def = &g_anim_defs[g_anim_defs_count++];
    *new_def = (anim_def_entry_t){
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
        .anim_names = (const char (*)[ANIM_NAME_MAX])names_flat,
        .anim_name_count = use_anims,
    };
    anim_name_lookup_build(new_def);

    anim_assign_from_def(a, new_def, fps);
    ecs_mask[i] |= CMP_MASK(CMP_ANIM);
}

bool ecs_anim_set_by_name(ecs_entity_t e, const char* name)
{
    int i = ent_index_checked(e);
    if (i < 0) return false;
    if (!(ecs_mask[i] & CMP_MASK(CMP_ANIM))) return false;
    if (!name || !name[0]) return false;
    cmp_anim_t* a = &cmp_anim[i];
#if DEBUG_BUILD
    const char* prev_name = "<none>";
    const char* current_name = ecs_anim_current_name(e);
    if (current_name && current_name[0]) prev_name = current_name;
#endif

    // early exit, to avoid reseting anim frame to first frame when animation unchanged
    if (a->anim_names && a->current_anim >= 0 &&
        a->current_anim < a->anim_count && a->current_anim < a->anim_name_count) {
        if (strncmp(a->anim_names[a->current_anim], name, ANIM_NAME_MAX) == 0) {
            return true;
        }
    }

    int next_anim = -1;
    uint64_t name_hash = fnv1a64_str_local(name);
    // per-definition hash lookup.
    next_anim = anim_name_lookup_find(a, name, name_hash);
    if (next_anim < 0 && a->anim_names) {
        // anim not found, do slow bounded linear scan.
        for (int anim = 0; anim < a->anim_count && anim < a->anim_name_count; ++anim) {
            if (strncmp(a->anim_names[anim], name, ANIM_NAME_MAX) == 0) {
                next_anim = anim;
                break;
            }
        }
    }

    if (next_anim >= 0) {
        a->current_anim = next_anim;
        a->frame_index = 0;
        a->current_time = 0.0f;
#if DEBUG_BUILD
        if (g_anim_log_enabled &&
            g_anim_log_target.idx == e.idx &&
            g_anim_log_target.gen == e.gen) {
            const char* next_name = ecs_anim_current_name(e);
            LOGC(LOGCAT_ECS, LOG_LVL_DEBUG,
                 "anim_change %u:%u \"%s\" -> \"%s\"",
                 e.idx, e.gen, prev_name, next_name ? next_name : "<none>");
        }
#endif
        return true;
    }
    LOGC(LOGCAT_ECS, LOG_LVL_WARN,
         "anim: missing animation name \"%s\" for entity %u:%u (anim_count=%d)",
         name, e.idx, e.gen, a->anim_count);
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
    if (!g_anim_arena.data) {
        if (!bump_init(&g_anim_arena, ANIM_ARENA_BYTES)) return;
    }
    char* names_flat = bump_alloc_type(&g_anim_arena, char, (size_t)n * ANIM_NAME_MAX);
    uint64_t* hashes = bump_alloc_type(&g_anim_arena, uint64_t, ANIM_NAME_LOOKUP_CAP);
    uint8_t* indices = bump_alloc_type(&g_anim_arena, uint8_t, ANIM_NAME_LOOKUP_CAP);
    if (!names_flat || !hashes || !indices) {
        LOGC(LOGCAT_ECS, LOG_LVL_FATAL,
             "anim: arena exhausted in ecs_anim_set_names (cap=%zu bytes) -- "
             "arena does not free; repeated set_names calls accumulate. "
             "Increase ECS_ANIM_ARENA_BYTES or avoid calling set_names per-frame.",
             ANIM_ARENA_BYTES);
        return;
    }

    for (int j = 0; j < n; ++j) {
        char* dst = names_flat + ((size_t)j * ANIM_NAME_MAX);
        strncpy(dst, names[j], ANIM_NAME_MAX - 1);
        dst[ANIM_NAME_MAX - 1] = '\0';
    }
    for (int j = 0; j < ANIM_NAME_LOOKUP_CAP; ++j) {
        hashes[j] = 0;
        indices[j] = UINT8_MAX;
    }
    for (int j = 0; j < n; ++j) {
        uint64_t h = fnv1a64_str_local(names_flat + ((size_t)j * ANIM_NAME_MAX));
        int slot = (int)(h % (uint64_t)ANIM_NAME_LOOKUP_CAP);
        for (int probe = 0; probe < ANIM_NAME_LOOKUP_CAP; ++probe) {
            int idx = (slot + probe) % ANIM_NAME_LOOKUP_CAP;
            if (indices[idx] == UINT8_MAX) {
                hashes[idx] = h;
                indices[idx] = (uint8_t)j;
                break;
            }
        }
    }

    a->anim_names = (const char (*)[ANIM_NAME_MAX])names_flat;
    a->anim_name_count = n;
    a->anim_name_hashes = hashes;
    a->anim_name_indices = indices;
    a->anim_name_lookup_cap = ANIM_NAME_LOOKUP_CAP;
}

const char* ecs_anim_current_name(ecs_entity_t e)
{
    int i = ent_index_checked(e);
    if (i < 0) return NULL;
    if (!(ecs_mask[i] & CMP_MASK(CMP_ANIM))) return NULL;
    const cmp_anim_t* a = &cmp_anim[i];
    if (!a->anim_names) return NULL;
    if (a->current_anim < 0 || a->current_anim >= a->anim_count) return NULL;
    if (a->current_anim >= a->anim_name_count) return NULL;
    return a->anim_names[a->current_anim];
}

void ecs_anim_debug_set_log_target(ecs_entity_t e, bool enabled)
{
#if DEBUG_BUILD
    g_anim_log_enabled = enabled;
    if (enabled) {
        g_anim_log_target = e;
    } else {
        g_anim_log_target = (ecs_entity_t){ .idx = UINT32_MAX, .gen = 0 };
    }
#else
    (void)e;
    (void)enabled;
#endif
}

bool ecs_anim_debug_get_log_target(ecs_entity_t* out_e)
{
#if DEBUG_BUILD
    if (out_e) *out_e = g_anim_log_target;
    return g_anim_log_enabled;
#else
    if (out_e) *out_e = (ecs_entity_t){ .idx = UINT32_MAX, .gen = 0 };
    return false;
#endif
}
