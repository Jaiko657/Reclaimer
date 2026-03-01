#include "engine/core/asset/asset.h"
#include "engine/core/asset/asset_backend.h"
#include "engine/core/logger/logger.h"
#include "engine/app/engine_scheduler/engine_scheduler.h"

#include <stdlib.h>
#include <string.h>

typedef struct Slot {
    gfx_texture* tex;
    uint32_t  gen;
    bool      used;
    uint32_t  refc;
    char*     path;
    size_t    bytes_gpu;
    uint64_t  last_used_stamp;
} Slot;

static Slot s_tex[MAX_TEX];
static uint64_t s_asset_use_stamp = 1;

static uint64_t next_use_stamp(void) {
    return s_asset_use_stamp++;
}

static Slot* slot_from_handle(tex_handle_t h) {
    if (h.idx >= MAX_TEX) return NULL;
    Slot* s = &s_tex[h.idx];
    if (!s->used || s->gen != h.gen) return NULL;
    return s;
}

static tex_handle_t make_handle(uint32_t idx, uint32_t gen) {
    tex_handle_t h; h.idx = idx; h.gen = gen; return h;
}

static char* xstrdup(const char* s) {
    if (!s) return NULL;
    size_t n = strlen(s) + 1;
    char* p = (char*)malloc(n);
    if (p) memcpy(p, s, n);
    return p;
}

static size_t cache_budget_bytes(void) {
    return (size_t)ASSET_GPU_CACHE_BUDGET_MB * 1024u * 1024u;
}

static size_t estimate_texture_gpu_bytes(const gfx_texture* tex) {
    int w = 0;
    int h = 0;
    if (!tex) return 0;
    if (!asset_backend_texture_size(tex, &w, &h)) return 0;
    if (w <= 0 || h <= 0) return 0;

    size_t base = (size_t)w * (size_t)h * 4u;
    /* Approximate full mip chain cost for RGBA8 textures. */
    return base + (base / 3u);
}

static size_t total_live_gpu_bytes(void) {
    size_t total = 0;
    for (int i = 0; i < MAX_TEX; ++i) {
        if (!s_tex[i].used) continue;
        total += s_tex[i].bytes_gpu;
    }
    return total;
}

static void unload_slot(Slot* s) {
    if (!s->used) return;
    if (s->tex) {
        asset_backend_unload_texture(s->tex);
        s->tex = NULL;
    }
    free(s->path);
    s->path = NULL;
    s->used = false;
    s->refc = 0;
    s->bytes_gpu = 0;
    s->last_used_stamp = 0;
}

static bool evict_one_zero_ref_lru(void) {
    int victim = -1;
    uint64_t oldest = UINT64_MAX;

    for (int i = 0; i < MAX_TEX; ++i) {
        Slot* s = &s_tex[i];
        if (!s->used || s->refc != 0) continue;
        if (s->last_used_stamp < oldest) {
            oldest = s->last_used_stamp;
            victim = i;
        }
    }

    if (victim < 0) return false;
    unload_slot(&s_tex[victim]);
    s_tex[victim].gen++;
    return true;
}

static void evict_until_within_budget(void) {
    size_t budget = cache_budget_bytes();
    while (total_live_gpu_bytes() > budget) {
        if (!evict_one_zero_ref_lru()) break;
    }
}

void asset_init(void) {
    memset(s_tex, 0, sizeof(s_tex));
    s_asset_use_stamp = 1;
}

void asset_shutdown(void) {
    for (int i = 0; i < MAX_TEX; ++i) {
        unload_slot(&s_tex[i]);
        s_tex[i].gen = 0;
    }
}

void asset_collect(void) {
    evict_until_within_budget();
}

static int find_by_path(const char* path) {
    if (!path) return -1;
    for (int i = 0; i < MAX_TEX; ++i) {
        Slot* s = &s_tex[i];
        if (s->used && s->path && strcmp(s->path, path) == 0) return i;
    }
    return -1;
}

tex_handle_t asset_acquire_texture(const char* path) {
    if (!path) return TEX_HANDLE_INVALID;

    int idx = find_by_path(path);
    if (idx >= 0) {
        Slot* s = &s_tex[idx];
        s->refc++;
        s->last_used_stamp = next_use_stamp();
        return make_handle((uint32_t)idx, s->gen);
    }

    for (int i = 0; i < MAX_TEX; ++i) {
        if (!s_tex[i].used) {
            Slot* s = &s_tex[i];
            gfx_texture* backend = asset_backend_load_texture(path);
            if (!backend) {
                LOGC(LOGCAT_ASSET, LOG_LVL_ERROR, "asset: backend failed to load '%s'", path);
                return TEX_HANDLE_INVALID;
            }
            s->tex = backend;
            s->used = true;
            s->refc = 1;
            free(s->path);
            s->path = xstrdup(path);
            s->bytes_gpu = estimate_texture_gpu_bytes(backend);
            s->last_used_stamp = next_use_stamp();
            evict_until_within_budget();
            return make_handle((uint32_t)i, s->gen);
        }
    }

    evict_until_within_budget();
    for (int i = 0; i < MAX_TEX; ++i) {
        if (!s_tex[i].used) {
            Slot* s = &s_tex[i];
            gfx_texture* backend = asset_backend_load_texture(path);
            if (!backend) {
                LOGC(LOGCAT_ASSET, LOG_LVL_ERROR, "asset: backend failed to load '%s'", path);
                return TEX_HANDLE_INVALID;
            }
            s->tex = backend;
            s->used = true;
            s->refc = 1;
            free(s->path);
            s->path = xstrdup(path);
            s->bytes_gpu = estimate_texture_gpu_bytes(backend);
            s->last_used_stamp = next_use_stamp();
            evict_until_within_budget();
            return make_handle((uint32_t)i, s->gen);
        }
    }

    LOGC(LOGCAT_ASSET, LOG_LVL_ERROR, "asset: out of texture slots (MAX_TEX=%i)", MAX_TEX);
    return TEX_HANDLE_INVALID;
}

void asset_addref_texture(tex_handle_t h) {
    Slot* s = slot_from_handle(h);
    if (s) {
        s->refc++;
        s->last_used_stamp = next_use_stamp();
    }
}

void asset_release_texture(tex_handle_t h) {
    Slot* s = slot_from_handle(h);
    if (!s) return;
    if (s->refc == 0) return;
    s->refc--;
}

SYSTEMS_ADAPT_VOID(sys_asset_collect_adapt, asset_collect)

bool asset_texture_valid(tex_handle_t h) {
    return slot_from_handle(h) != NULL;
}

bool asset_texture_size(tex_handle_t h, int* out_w, int* out_h) {
    if (out_w) *out_w = 0;
    if (out_h) *out_h = 0;
    Slot* s = slot_from_handle(h);
    if (!s || !s->tex) {
        LOGC(LOGCAT_ASSET, LOG_LVL_WARN, "asset_texture_size: invalid texture handle");
        return false;
    }
    if (!asset_backend_texture_size(s->tex, out_w, out_h)) {
        LOGC(LOGCAT_ASSET, LOG_LVL_WARN, "asset_texture_size: backend size query failed");
        return false;
    }
    return true;
}

const char* asset_texture_path(tex_handle_t h) {
    Slot* s = slot_from_handle(h);
    return s ? s->path : NULL;
}

uint32_t asset_texture_refcount(tex_handle_t h) {
    Slot* s = slot_from_handle(h);
    return s ? s->refc : 0;
}

#if DEBUG_BUILD
bool asset_debug_get_stats(asset_debug_stats_t* out_stats)
{
    if (!out_stats) return false;

    asset_debug_stats_t stats = {0};
    stats.budget_bytes = cache_budget_bytes();

    for (int i = 0; i < MAX_TEX; ++i) {
        const Slot* s = &s_tex[i];
        if (!s->used) continue;

        stats.used_slots++;
        stats.live_gpu_bytes += s->bytes_gpu;
        if (s->refc > 0) {
            stats.referenced_slots++;
            stats.referenced_gpu_bytes += s->bytes_gpu;
        } else {
            stats.cached_slots++;
            stats.cached_gpu_bytes += s->bytes_gpu;
        }
    }

    *out_stats = stats;
    return true;
}
#endif

void asset_log_debug(void) {
    LOGC(LOGCAT_ASSET, LOG_LVL_DEBUG, "---- Asset Texture Debug Dump ----");
    for (int i = 0; i < MAX_TEX; ++i) {
        Slot* s = &s_tex[i];
        if (!s->used) continue;
        AssetBackendDebugInfo info = {0};
        asset_backend_debug_info(s->tex, &info);
        LOGC(LOGCAT_ASSET, LOG_LVL_DEBUG,
             "[%04d] gen=%u refc=%u bytes=%zu last=%llu path=\"%s\" tex.id=%u (%dx%d)",
             i,
             s->gen,
             s->refc,
             s->bytes_gpu,
             (unsigned long long)s->last_used_stamp,
             s->path ? s->path : "(null)",
             info.id,
             info.width,
             info.height);
    }
    LOGC(LOGCAT_ASSET, LOG_LVL_DEBUG, "----------------------------------");
}

void asset_reload_all(void) {
    asset_backend_reload_all_begin();
    for (int i = 0; i < MAX_TEX; ++i) {
        Slot* s = &s_tex[i];
        if (!s->used || !s->path || !s->tex) continue;
        asset_backend_reload_texture(s->tex, s->path);
    }
    asset_backend_reload_all_end();
}

const gfx_texture* asset_lookup_texture(tex_handle_t h) {
    Slot* s = slot_from_handle(h);
    if (s) s->last_used_stamp = next_use_stamp();
    return s ? s->tex : NULL;
}
