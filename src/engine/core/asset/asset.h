#pragma once
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include "engine/core/asset/tex_handle.h"

#define MAX_TEX 1024
#define ASSET_GPU_CACHE_BUDGET_MB 64u

void asset_init(void);
void asset_shutdown(void);
void asset_collect(void);

//DEBUG FEATURES
void asset_reload_all(void);
void asset_log_debug(void);

typedef struct {
    uint32_t used_slots;
    uint32_t referenced_slots;
    uint32_t cached_slots;
    size_t   live_gpu_bytes;
    size_t   referenced_gpu_bytes;
    size_t   cached_gpu_bytes;
    size_t   budget_bytes;
} asset_debug_stats_t;

tex_handle_t asset_acquire_texture(const char* path); // +1 (load or reuse)
void         asset_addref_texture(tex_handle_t h);    // +1
void         asset_release_texture(tex_handle_t h);   // -1 (actual unload deferred to collect)

bool         asset_texture_valid(tex_handle_t h);
bool         asset_texture_size(tex_handle_t h, int* out_w, int* out_h);
const char*  asset_texture_path(tex_handle_t h);
uint32_t     asset_texture_refcount(tex_handle_t h);

#if DEBUG_BUILD
bool asset_debug_get_stats(asset_debug_stats_t* out_stats);
#else
static inline bool asset_debug_get_stats(asset_debug_stats_t* out_stats) { (void)out_stats; return false; }
#endif
