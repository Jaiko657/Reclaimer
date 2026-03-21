#include "game/services/navigation/nav_dynamic_occupancy.h"

#include "engine/ecs/core/ecs_core.h"
#include "engine/ecs/ecs_engine.h"
#include "engine/debug/profile_trace/profiler_trace.h"
#include "engine/services/room_entity_map/room_entity_map.h"
#include "engine/world/world_areas.h"
#include "engine/world/world_query.h"
#include "game/ecs/ecs_game.h"

#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    bool geometry_ready;
    room_id_t room_id;
    uint32_t world_gen;
    int subtile_size;
    int base_sx;
    int base_sy;
    int local_w;
    int local_h;
    uint8_t* room_mask;
    uint16_t* occupancy_counts;
    uint64_t state_hash;
    int candidate_count;
    int blocker_count;
    int stamped_subtiles;
} nav_dynamic_room_cache_t;

static nav_dynamic_occupancy_stats_t g_last_stats = {0};
static const uint8_t NAV_DYNAMIC_ENTITY_COST = 100u;
static unsigned char* g_seen_scratch = NULL;
static size_t g_seen_scratch_cap = 0;
static nav_dynamic_room_cache_t g_room_caches[WORLD_AREAS_MAX_ROOMS];

static unsigned char* nav_dynamic_seen_scratch_acquire(void)
{
    const size_t need = (size_t)ECS_MAX_ENTITIES;
    if (need == 0) return NULL;
    if (g_seen_scratch_cap < need) {
        unsigned char* p = (unsigned char*)realloc(g_seen_scratch, need);
        if (!p) return NULL;
        g_seen_scratch = p;
        g_seen_scratch_cap = need;
    }
    memset(g_seen_scratch, 0, need);
    return g_seen_scratch;
}

static uint64_t nav_hash_mix_u64(uint64_t h, uint64_t v)
{
    h ^= v;
    h *= 1099511628211ull;
    return h;
}

static uint64_t nav_hash_mix_i32(uint64_t h, int v)
{
    return nav_hash_mix_u64(h, (uint32_t)v);
}

static void nav_dynamic_stats_store(const nav_dynamic_occupancy_t* occ)
{
    if (!occ) {
        g_last_stats = (nav_dynamic_occupancy_stats_t){0};
        return;
    }

    g_last_stats = (nav_dynamic_occupancy_stats_t){
        .valid = (occ->room_cache != NULL)
              || (occ->exit_room_cache != NULL)
              || (occ->extra_cost_subtiles != NULL),
        .self_entity_idx = occ->self_entity_idx,
        .nav_room_id = occ->nav_room_id,
        .nav_exit_room_id = occ->nav_exit_room_id,
        .candidate_count = occ->candidate_count,
        .blocker_count = occ->blocker_count,
        .stamped_subtiles = occ->stamped_subtiles,
    };
}

static bool nav_dynamic_candidate_mask_matches(int idx)
{
    const ComponentMask req = CMP_MASK(CMP_POS) | CMP_MASK(CMP_COL) | CMP_MASK(CMP_PHYS_BODY);
    if (idx < 0 || idx >= ECS_MAX_ENTITIES) return false;
    if (!ecs_alive_idx(idx)) return false;
    if ((ecs_mask[idx] & CMP_MASK(CMP_PLAYER)) != 0) return false;
    if ((ecs_mask[idx] & req) != req) return false;
    if (!cmp_phys_body[idx].created) return false;
    if (cmp_col[idx].hx <= 0.0f || cmp_col[idx].hy <= 0.0f) return false;
    return true;
}

static void nav_dynamic_entity_subtile_bounds(int idx,
                                              int ss,
                                              int* out_sx0, int* out_sy0,
                                              int* out_sx1, int* out_sy1)
{
    float left = cmp_pos[idx].x - cmp_col[idx].hx;
    float right = cmp_pos[idx].x + cmp_col[idx].hx;
    float bottom = cmp_pos[idx].y - cmp_col[idx].hy;
    float top = cmp_pos[idx].y + cmp_col[idx].hy;

    if (cmp_col[idx].hx > 0.0f) right = nextafterf(right, -INFINITY);
    if (cmp_col[idx].hy > 0.0f) top = nextafterf(top, -INFINITY);

    if (out_sx0) *out_sx0 = (int)floorf(left / (float)ss);
    if (out_sy0) *out_sy0 = (int)floorf(bottom / (float)ss);
    if (out_sx1) *out_sx1 = (int)floorf(right / (float)ss);
    if (out_sy1) *out_sy1 = (int)floorf(top / (float)ss);
}

static void nav_dynamic_room_cache_clear(nav_dynamic_room_cache_t* cache)
{
    if (!cache) return;
    free(cache->room_mask);
    free(cache->occupancy_counts);
    *cache = (nav_dynamic_room_cache_t){0};
    cache->room_id = ROOM_ID_INVALID;
}

static void nav_dynamic_room_cache_clear_all(void)
{
    for (int i = 0; i < WORLD_AREAS_MAX_ROOMS; ++i) {
        nav_dynamic_room_cache_clear(&g_room_caches[i]);
    }
}

static bool nav_dynamic_rect_subtiles_clamped(const area_rect_t* rect,
                                              int ss,
                                              int grid_w,
                                              int grid_h,
                                              int* out_l,
                                              int* out_t,
                                              int* out_r,
                                              int* out_b)
{
    int left = (int)floorf(rect->x / (float)ss);
    int top = (int)floorf(rect->y / (float)ss);
    int right = (int)floorf((rect->x + rect->w) / (float)ss) - 1;
    int bottom = (int)floorf((rect->y + rect->h) / (float)ss) - 1;

    if (left < 0) left = 0;
    if (top < 0) top = 0;
    if (right >= grid_w) right = grid_w - 1;
    if (bottom >= grid_h) bottom = grid_h - 1;
    if (left > right || top > bottom) return false;

    *out_l = left;
    *out_t = top;
    *out_r = right;
    *out_b = bottom;
    return true;
}

static bool nav_dynamic_room_cache_prepare_geometry(nav_dynamic_room_cache_t* cache, int room_id)
{
    ProfilerSubscopeHandle scope = PROFILE_SUB_BEGIN("room_cache_prepare_geometry");
    if (!cache) {
        PROFILE_SUB_END(scope);
        return false;
    }
    if (room_id < 0 || room_id >= WORLD_AREAS_MAX_ROOMS) {
        PROFILE_SUB_END(scope);
        return false;
    }
    if (!world_areas_ready()) {
        PROFILE_SUB_END(scope);
        return false;
    }

    const area_room_t* room = world_areas_room_by_id((room_id_t)room_id);
    if (!room || room->rect_count <= 0) {
        PROFILE_SUB_END(scope);
        return false;
    }

    int tiles_w = 0;
    int tiles_h = 0;
    const int ss = world_subtile_size();
    const int tile_px = world_tile_size();
    if (ss <= 0 || tile_px <= 0 || tile_px % ss != 0) {
        PROFILE_SUB_END(scope);
        return false;
    }
    if (!world_size_tiles(&tiles_w, &tiles_h)) {
        PROFILE_SUB_END(scope);
        return false;
    }

    const int subtiles_per_tile = tile_px / ss;
    const int grid_w = tiles_w * subtiles_per_tile;
    const int grid_h = tiles_h * subtiles_per_tile;
    if (grid_w <= 0 || grid_h <= 0) {
        PROFILE_SUB_END(scope);
        return false;
    }

    int min_sx = grid_w;
    int min_sy = grid_h;
    int max_sx = -1;
    int max_sy = -1;

    for (int i = 0; i < room->rect_count; ++i) {
        int l = 0, t = 0, r = 0, b = 0;
        if (!nav_dynamic_rect_subtiles_clamped(&room->rects[i], ss, grid_w, grid_h, &l, &t, &r, &b)) {
            continue;
        }
        if (l < min_sx) min_sx = l;
        if (t < min_sy) min_sy = t;
        if (r > max_sx) max_sx = r;
        if (b > max_sy) max_sy = b;
    }

    if (max_sx < 0 || max_sy < 0) {
        PROFILE_SUB_END(scope);
        return false;
    }

    const int local_w = max_sx - min_sx + 1;
    const int local_h = max_sy - min_sy + 1;
    if (local_w <= 0 || local_h <= 0) {
        PROFILE_SUB_END(scope);
        return false;
    }

    const size_t count = (size_t)local_w * (size_t)local_h;
    uint8_t* room_mask = (uint8_t*)realloc(cache->room_mask, count);
    if (!room_mask) {
        PROFILE_SUB_END(scope);
        return false;
    }
    uint16_t* occupancy_counts = (uint16_t*)realloc(cache->occupancy_counts, count * sizeof(uint16_t));
    if (!occupancy_counts) {
        cache->room_mask = room_mask;
        PROFILE_SUB_END(scope);
        return false;
    }

    memset(room_mask, 0, count);
    memset(occupancy_counts, 0, count * sizeof(uint16_t));

    for (int i = 0; i < room->rect_count; ++i) {
        int l = 0, t = 0, r = 0, b = 0;
        if (!nav_dynamic_rect_subtiles_clamped(&room->rects[i], ss, grid_w, grid_h, &l, &t, &r, &b)) {
            continue;
        }
        for (int sy = t; sy <= b; ++sy) {
            const int local_y = sy - min_sy;
            uint8_t* row = room_mask + (size_t)local_y * (size_t)local_w;
            for (int sx = l; sx <= r; ++sx) {
                row[sx - min_sx] = 1;
            }
        }
    }

    cache->room_id = (room_id_t)room_id;
    cache->world_gen = world_map_generation();
    cache->subtile_size = ss;
    cache->base_sx = min_sx;
    cache->base_sy = min_sy;
    cache->local_w = local_w;
    cache->local_h = local_h;
    cache->room_mask = room_mask;
    cache->occupancy_counts = occupancy_counts;
    cache->state_hash = 0;
    cache->candidate_count = 0;
    cache->blocker_count = 0;
    cache->stamped_subtiles = 0;
    cache->geometry_ready = true;
    PROFILE_SUB_END(scope);
    return true;
}

static nav_dynamic_room_cache_t* nav_dynamic_room_cache_acquire(int room_id)
{
    ProfilerSubscopeHandle scope = PROFILE_SUB_BEGIN("room_cache_acquire");
    if (room_id < 0 || room_id >= WORLD_AREAS_MAX_ROOMS) {
        PROFILE_SUB_END(scope);
        return NULL;
    }
    nav_dynamic_room_cache_t* cache = &g_room_caches[room_id];
    if (!cache->geometry_ready || cache->world_gen != world_map_generation()) {
        nav_dynamic_room_cache_clear(cache);
        if (!nav_dynamic_room_cache_prepare_geometry(cache, room_id)) {
            nav_dynamic_room_cache_clear(cache);
            PROFILE_SUB_END(scope);
            return NULL;
        }
    }
    PROFILE_SUB_END(scope);
    return cache;
}

static bool nav_dynamic_room_cache_stamp_entity(nav_dynamic_room_cache_t* cache, int idx)
{
    int sx0 = 0, sy0 = 0, sx1 = 0, sy1 = 0;
    nav_dynamic_entity_subtile_bounds(idx, cache->subtile_size, &sx0, &sy0, &sx1, &sy1);

    if (sx0 < cache->base_sx) sx0 = cache->base_sx;
    if (sy0 < cache->base_sy) sy0 = cache->base_sy;
    if (sx1 >= cache->base_sx + cache->local_w) sx1 = cache->base_sx + cache->local_w - 1;
    if (sy1 >= cache->base_sy + cache->local_h) sy1 = cache->base_sy + cache->local_h - 1;
    if (sx0 > sx1 || sy0 > sy1) return false;

    bool entity_stamped = false;
    for (int sy = sy0; sy <= sy1; ++sy) {
        const int local_y = sy - cache->base_sy;
        for (int sx = sx0; sx <= sx1; ++sx) {
            const int local_x = sx - cache->base_sx;
            const size_t cell_idx = (size_t)local_y * (size_t)cache->local_w + (size_t)local_x;
            if (!cache->room_mask[cell_idx]) continue;
            if (cache->occupancy_counts[cell_idx] == 0) {
                cache->stamped_subtiles++;
            }
            cache->occupancy_counts[cell_idx]++;
            entity_stamped = true;
        }
    }

    if (entity_stamped) cache->blocker_count++;
    return entity_stamped;
}

static uint64_t nav_dynamic_room_cache_compute_hash(const room_entity_list_t* list, int ss)
{
    uint64_t hash = 1469598103934665603ull;
    if (!list) return hash;

    for (int i = 0; i < list->count; ++i) {
        const int idx = list->entity_idx[i];
        if (!nav_dynamic_candidate_mask_matches(idx)) continue;

        int sx0 = 0, sy0 = 0, sx1 = 0, sy1 = 0;
        nav_dynamic_entity_subtile_bounds(idx, ss, &sx0, &sy0, &sx1, &sy1);

        hash = nav_hash_mix_i32(hash, idx);
        hash = nav_hash_mix_i32(hash, sx0);
        hash = nav_hash_mix_i32(hash, sy0);
        hash = nav_hash_mix_i32(hash, sx1);
        hash = nav_hash_mix_i32(hash, sy1);
    }

    return hash;
}

static bool nav_dynamic_room_cache_refresh(nav_dynamic_room_cache_t* cache)
{
    ProfilerSubscopeHandle scope = PROFILE_SUB_BEGIN("room_cache_refresh");
    if (!cache || !cache->geometry_ready) {
        PROFILE_SUB_END(scope);
        return false;
    }

    const room_entity_list_t* list = room_entity_map_get((int)cache->room_id);
    const uint64_t new_hash = nav_dynamic_room_cache_compute_hash(list, cache->subtile_size);
    if (cache->state_hash == new_hash) {
        PROFILE_SUB_END(scope);
        return true;
    }

    const size_t count = (size_t)cache->local_w * (size_t)cache->local_h;
    ProfilerSubscopeHandle clear_scope = PROFILE_SUB_BEGIN("room_cache_clear_counts");
    memset(cache->occupancy_counts, 0, count * sizeof(uint16_t));
    PROFILE_SUB_END(clear_scope);
    cache->state_hash = new_hash;
    cache->candidate_count = 0;
    cache->blocker_count = 0;
    cache->stamped_subtiles = 0;

    if (!list) {
        PROFILE_SUB_END(scope);
        return true;
    }

    ProfilerSubscopeHandle stamp_scope = PROFILE_SUB_BEGIN("room_cache_stamp_entities");
    for (int i = 0; i < list->count; ++i) {
        const int idx = list->entity_idx[i];
        if (!nav_dynamic_candidate_mask_matches(idx)) continue;
        cache->candidate_count++;
        nav_dynamic_room_cache_stamp_entity(cache, idx);
    }
    PROFILE_SUB_END(stamp_scope);

    PROFILE_SUB_END(scope);
    return true;
}

static int nav_dynamic_room_cache_cell_count(const nav_dynamic_room_cache_t* cache, int sx, int sy)
{
    if (!cache || !cache->geometry_ready) return 0;
    const int local_x = sx - cache->base_sx;
    const int local_y = sy - cache->base_sy;
    if (local_x < 0 || local_y < 0 || local_x >= cache->local_w || local_y >= cache->local_h) return 0;
    const size_t idx = (size_t)local_y * (size_t)cache->local_w + (size_t)local_x;
    if (!cache->room_mask[idx]) return 0;
    return cache->occupancy_counts[idx];
}

static bool nav_dynamic_self_affects_room_cell(const nav_dynamic_occupancy_t* occ,
                                               const nav_dynamic_room_cache_t* cache,
                                               bool self_blocks_room,
                                               int sx,
                                               int sy)
{
    if (!occ || !cache || !self_blocks_room) return false;
    if (sx < occ->self_sx0 || sx > occ->self_sx1 || sy < occ->self_sy0 || sy > occ->self_sy1) return false;
    return nav_dynamic_room_cache_cell_count(cache, sx, sy) > 0;
}

void nav_dynamic_occupancy_init(nav_dynamic_occupancy_t* occ)
{
    if (!occ) return;
    memset(occ, 0, sizeof(*occ));
    occ->self_entity_idx = -1;
    occ->nav_room_id = -1;
    occ->nav_exit_room_id = -1;
    occ->self_sx0 = 1;
    occ->self_sx1 = 0;
    occ->self_sy0 = 1;
    occ->self_sy1 = 0;
}

void nav_dynamic_occupancy_reset(nav_dynamic_occupancy_t* occ)
{
    if (!occ) return;
    free(occ->extra_cost_subtiles);
    nav_dynamic_occupancy_init(occ);
    nav_dynamic_room_cache_clear_all();
    free(g_seen_scratch);
    g_seen_scratch = NULL;
    g_seen_scratch_cap = 0;
    nav_dynamic_stats_store(NULL);
}

static bool nav_dynamic_self_blocks_room(const nav_dynamic_occupancy_t* occ, int room_id)
{
    if (!occ) return false;
    if (!nav_dynamic_candidate_mask_matches(occ->self_entity_idx)) return false;

    const room_entity_list_t* list = room_entity_map_get(room_id);
    if (!list) return false;
    for (int i = 0; i < list->count; ++i) {
        if (list->entity_idx[i] == occ->self_entity_idx) return true;
    }
    return false;
}

static bool nav_dynamic_build_room_scoped(nav_dynamic_occupancy_t* occ,
                                          int self_entity_idx,
                                          int nav_room_id,
                                          int nav_exit_room_id)
{
    ProfilerSubscopeHandle scope = PROFILE_SUB_BEGIN("build_room_scoped");
    nav_dynamic_room_cache_t* room_cache = nav_dynamic_room_cache_acquire(nav_room_id);
    if (!room_cache || !nav_dynamic_room_cache_refresh(room_cache)) {
        nav_dynamic_stats_store(NULL);
        PROFILE_SUB_END(scope);
        return false;
    }

    nav_dynamic_room_cache_t* exit_cache = NULL;
    if (nav_exit_room_id >= 0 && nav_exit_room_id != nav_room_id) {
        exit_cache = nav_dynamic_room_cache_acquire(nav_exit_room_id);
        if (!exit_cache || !nav_dynamic_room_cache_refresh(exit_cache)) {
            nav_dynamic_stats_store(NULL);
            PROFILE_SUB_END(scope);
            return false;
        }
    }

    occ->self_entity_idx = self_entity_idx;
    occ->nav_room_id = nav_room_id;
    occ->nav_exit_room_id = nav_exit_room_id;
    occ->subtile_size = room_cache->subtile_size;
    occ->room_cache = room_cache;
    occ->exit_room_cache = exit_cache;
    occ->candidate_count = room_cache->candidate_count + (exit_cache ? exit_cache->candidate_count : 0);
    occ->blocker_count = room_cache->blocker_count + (exit_cache ? exit_cache->blocker_count : 0);
    occ->stamped_subtiles = room_cache->stamped_subtiles + (exit_cache ? exit_cache->stamped_subtiles : 0);
    occ->grid_w = room_cache->local_w + (exit_cache ? exit_cache->local_w : 0);
    occ->grid_h = room_cache->local_h + (exit_cache ? exit_cache->local_h : 0);
    occ->extra_cost_subtiles = NULL;

    occ->self_blocks_nav_room = nav_dynamic_self_blocks_room(occ, nav_room_id);
    occ->self_blocks_exit_room = (nav_exit_room_id >= 0 && nav_exit_room_id != nav_room_id)
        ? nav_dynamic_self_blocks_room(occ, nav_exit_room_id)
        : false;

    if (nav_dynamic_candidate_mask_matches(self_entity_idx)) {
        nav_dynamic_entity_subtile_bounds(self_entity_idx,
                                          occ->subtile_size,
                                          &occ->self_sx0,
                                          &occ->self_sy0,
                                          &occ->self_sx1,
                                          &occ->self_sy1);
    } else {
        occ->self_sx0 = 1;
        occ->self_sx1 = 0;
        occ->self_sy0 = 1;
        occ->self_sy1 = 0;
    }

    nav_dynamic_stats_store(occ);
    PROFILE_SUB_END(scope);
    return true;
}

static bool nav_dynamic_scope_allows_room(int nav_room_id, int nav_exit_room_id, int room_id)
{
    return world_areas_nav_scoped_room_allows(nav_room_id, nav_exit_room_id, room_id);
}

static bool nav_dynamic_scope_allows_point(int nav_room_id, int nav_exit_room_id, float wx, float wy)
{
    int cell_room = world_areas_room_id_for_nav_walk(wx, wy);
    return nav_dynamic_scope_allows_room(nav_room_id, nav_exit_room_id, cell_room);
}

static bool nav_dynamic_scope_allows_entity_center(int nav_room_id, int nav_exit_room_id, int idx)
{
    const float x = cmp_pos[idx].x;
    const float y = cmp_pos[idx].y;

    const area_door_t* door = world_areas_door_at_point(x, y);
    if (door) {
        return nav_dynamic_scope_allows_room(nav_room_id, nav_exit_room_id, door->room_a)
            || nav_dynamic_scope_allows_room(nav_room_id, nav_exit_room_id, door->room_b);
    }

    room_id_t rid = ROOM_ID_INVALID;
    world_areas_point_kind_t kind = world_areas_room_at_point(x, y, &rid);
    if (kind == WORLD_AREAS_POINT_IN_ROOM) {
        return nav_dynamic_scope_allows_room(nav_room_id, nav_exit_room_id, (int)rid);
    }

    return false;
}

static void nav_dynamic_stamp_entity_global(nav_dynamic_occupancy_t* occ, int idx)
{
    const int ss = occ->subtile_size;
    const int grid_w = occ->grid_w;
    const int grid_h = occ->grid_h;

    float left = cmp_pos[idx].x - cmp_col[idx].hx;
    float right = cmp_pos[idx].x + cmp_col[idx].hx;
    float bottom = cmp_pos[idx].y - cmp_col[idx].hy;
    float top = cmp_pos[idx].y + cmp_col[idx].hy;

    if (cmp_col[idx].hx > 0.0f) right = nextafterf(right, -INFINITY);
    if (cmp_col[idx].hy > 0.0f) top = nextafterf(top, -INFINITY);

    int sx0 = (int)floorf(left / (float)ss);
    int sx1 = (int)floorf(right / (float)ss);
    int sy0 = (int)floorf(bottom / (float)ss);
    int sy1 = (int)floorf(top / (float)ss);

    if (sx0 < 0) sx0 = 0;
    if (sy0 < 0) sy0 = 0;
    if (sx1 >= grid_w) sx1 = grid_w - 1;
    if (sy1 >= grid_h) sy1 = grid_h - 1;
    if (sx0 > sx1 || sy0 > sy1) return;

    bool entity_stamped = false;
    for (int sy = sy0; sy <= sy1; ++sy) {
        for (int sx = sx0; sx <= sx1; ++sx) {
            const float cx = ((float)sx + 0.5f) * (float)ss;
            const float cy = ((float)sy + 0.5f) * (float)ss;
            if (!nav_dynamic_scope_allows_point(occ->nav_room_id, occ->nav_exit_room_id, cx, cy)) continue;

            const size_t cell_idx = (size_t)sy * (size_t)grid_w + (size_t)sx;
            if (occ->extra_cost_subtiles[cell_idx] != NAV_DYNAMIC_ENTITY_COST) {
                occ->extra_cost_subtiles[cell_idx] = NAV_DYNAMIC_ENTITY_COST;
                occ->stamped_subtiles++;
            }
            entity_stamped = true;
        }
    }

    if (entity_stamped) occ->blocker_count++;
}

static void nav_dynamic_consider_entity_global(nav_dynamic_occupancy_t* occ, int idx, unsigned char* seen)
{
    if (idx < 0 || idx >= ECS_MAX_ENTITIES) return;
    if (seen[idx]) return;
    seen[idx] = 1;
    if (idx == occ->self_entity_idx) return;
    if (!nav_dynamic_candidate_mask_matches(idx)) return;
    if (!nav_dynamic_scope_allows_entity_center(occ->nav_room_id, occ->nav_exit_room_id, idx)) return;

    occ->candidate_count++;
    nav_dynamic_stamp_entity_global(occ, idx);
}

static bool nav_dynamic_build_global_fallback(nav_dynamic_occupancy_t* occ,
                                              int self_entity_idx,
                                              int nav_room_id,
                                              int nav_exit_room_id)
{
    ProfilerSubscopeHandle scope = PROFILE_SUB_BEGIN("build_global_fallback");
    const int prev_grid_w = occ->grid_w;
    const int prev_grid_h = occ->grid_h;
    const int prev_subtile_size = occ->subtile_size;
    unsigned char* prev_extra_costs = occ->extra_cost_subtiles;

    occ->self_entity_idx = -1;
    occ->nav_room_id = -1;
    occ->nav_exit_room_id = -1;
    occ->candidate_count = 0;
    occ->blocker_count = 0;
    occ->stamped_subtiles = 0;
    occ->room_cache = NULL;
    occ->exit_room_cache = NULL;
    occ->self_blocks_nav_room = false;
    occ->self_blocks_exit_room = false;

    int tiles_w = 0;
    int tiles_h = 0;
    const int ss = world_subtile_size();
    const int tile_px = world_tile_size();
    if (ss <= 0 || tile_px <= 0 || tile_px % ss != 0) {
        nav_dynamic_stats_store(NULL);
        PROFILE_SUB_END(scope);
        return false;
    }
    if (!world_size_tiles(&tiles_w, &tiles_h)) {
        nav_dynamic_stats_store(NULL);
        PROFILE_SUB_END(scope);
        return false;
    }

    const int subtiles_per_tile = tile_px / ss;
    const int grid_w = tiles_w * subtiles_per_tile;
    const int grid_h = tiles_h * subtiles_per_tile;
    if (grid_w <= 0 || grid_h <= 0) {
        nav_dynamic_stats_store(NULL);
        PROFILE_SUB_END(scope);
        return false;
    }

    const size_t count = (size_t)grid_w * (size_t)grid_h;
    unsigned char* extra_costs = prev_extra_costs;
    const bool same_shape = extra_costs
        && prev_grid_w == grid_w
        && prev_grid_h == grid_h
        && prev_subtile_size == ss;
    if (!same_shape) {
        unsigned char* p = (unsigned char*)realloc(extra_costs, count);
        if (!p) {
            nav_dynamic_stats_store(NULL);
            PROFILE_SUB_END(scope);
            return false;
        }
        extra_costs = p;
    }
    if (!extra_costs) {
        nav_dynamic_stats_store(NULL);
        PROFILE_SUB_END(scope);
        return false;
    }
    ProfilerSubscopeHandle clear_scope = PROFILE_SUB_BEGIN("global_clear_costs");
    memset(extra_costs, 0, count);
    PROFILE_SUB_END(clear_scope);

    occ->self_entity_idx = self_entity_idx;
    occ->nav_room_id = nav_room_id;
    occ->nav_exit_room_id = nav_exit_room_id;
    occ->grid_w = grid_w;
    occ->grid_h = grid_h;
    occ->subtile_size = ss;
    occ->extra_cost_subtiles = extra_costs;

    unsigned char* seen = nav_dynamic_seen_scratch_acquire();
    if (!seen) {
        nav_dynamic_stats_store(occ);
        PROFILE_SUB_END(scope);
        return true;
    }

    bool used_room_map = false;
    ProfilerSubscopeHandle stamp_scope = PROFILE_SUB_BEGIN("global_stamp_entities");
    if (nav_room_id >= 0) {
        const room_entity_list_t* list = room_entity_map_get(nav_room_id);
        if (list) {
            used_room_map = true;
            for (int i = 0; i < list->count; ++i) {
                nav_dynamic_consider_entity_global(occ, list->entity_idx[i], seen);
            }
        }
    }
    if (nav_exit_room_id >= 0 && nav_exit_room_id != nav_room_id) {
        const room_entity_list_t* list = room_entity_map_get(nav_exit_room_id);
        if (list) {
            used_room_map = true;
            for (int i = 0; i < list->count; ++i) {
                nav_dynamic_consider_entity_global(occ, list->entity_idx[i], seen);
            }
        }
    }

    if (!used_room_map) {
        for (int idx = 0; idx < ECS_MAX_ENTITIES; ++idx) {
            nav_dynamic_consider_entity_global(occ, idx, seen);
        }
    }
    PROFILE_SUB_END(stamp_scope);

    nav_dynamic_stats_store(occ);
    PROFILE_SUB_END(scope);
    return true;
}

bool nav_dynamic_occupancy_build(nav_dynamic_occupancy_t* occ,
                                 int self_entity_idx,
                                 int nav_room_id,
                                 int nav_exit_room_id)
{
    if (!occ) return false;
    if (nav_room_id >= 0) {
        return nav_dynamic_build_room_scoped(occ, self_entity_idx, nav_room_id, nav_exit_room_id);
    }
    return nav_dynamic_build_global_fallback(occ, self_entity_idx, nav_room_id, nav_exit_room_id);
}

void nav_dynamic_occupancy_debug_iterate(nav_dynamic_debug_tile_fn fn, void* user)
{
    if (!fn) return;
    for (int i = 0; i < WORLD_AREAS_MAX_ROOMS; ++i) {
        const nav_dynamic_room_cache_t* cache = &g_room_caches[i];
        if (!cache->geometry_ready) continue;
        const int ss = cache->subtile_size;
        if (ss <= 0) continue;
        for (int ly = 0; ly < cache->local_h; ++ly) {
            for (int lx = 0; lx < cache->local_w; ++lx) {
                size_t cell = (size_t)ly * (size_t)cache->local_w + (size_t)lx;
                uint8_t  mask  = cache->room_mask[cell];
                uint16_t count = cache->occupancy_counts[cell];
                float wx = (float)((cache->base_sx + lx) * ss);
                float wy = (float)((cache->base_sy + ly) * ss);
                fn(wx, wy, ss, mask, count, user);
            }
        }
    }
}

uint8_t nav_dynamic_occupancy_rect_cost(const nav_dynamic_occupancy_t* occ,
                                        float cx, float cy,
                                        float hx, float hy)
{
    if (!occ) return 0;

    if (occ->room_cache || occ->exit_room_cache) {
        const nav_dynamic_room_cache_t* room_cache = (const nav_dynamic_room_cache_t*)occ->room_cache;
        const nav_dynamic_room_cache_t* exit_cache = (const nav_dynamic_room_cache_t*)occ->exit_room_cache;
        if ((!room_cache || !room_cache->geometry_ready) && (!exit_cache || !exit_cache->geometry_ready)) {
            return 0;
        }

        float left = cx - hx;
        float right = cx + hx;
        float bottom = cy - hy;
        float top = cy + hy;

        if (hx > 0.0f) right = nextafterf(right, -INFINITY);
        if (hy > 0.0f) top = nextafterf(top, -INFINITY);

        const int ss = occ->subtile_size;
        int sx0 = (int)floorf(left / (float)ss);
        int sx1 = (int)floorf(right / (float)ss);
        int sy0 = (int)floorf(bottom / (float)ss);
        int sy1 = (int)floorf(top / (float)ss);

        for (int sy = sy0; sy <= sy1; ++sy) {
            for (int sx = sx0; sx <= sx1; ++sx) {
                int room_count = nav_dynamic_room_cache_cell_count(room_cache, sx, sy);
                if (room_count > 0
                    && nav_dynamic_self_affects_room_cell(occ, room_cache, occ->self_blocks_nav_room, sx, sy)) {
                    room_count--;
                }
                if (room_count > 0) return NAV_DYNAMIC_ENTITY_COST;

                int exit_count = nav_dynamic_room_cache_cell_count(exit_cache, sx, sy);
                if (exit_count > 0
                    && nav_dynamic_self_affects_room_cell(occ, exit_cache, occ->self_blocks_exit_room, sx, sy)) {
                    exit_count--;
                }
                if (exit_count > 0) return NAV_DYNAMIC_ENTITY_COST;
            }
        }
        return 0;
    }

    if (!occ->extra_cost_subtiles || occ->grid_w <= 0 || occ->grid_h <= 0 || occ->subtile_size <= 0) {
        return 0;
    }

    float left = cx - hx;
    float right = cx + hx;
    float bottom = cy - hy;
    float top = cy + hy;

    if (hx > 0.0f) right = nextafterf(right, -INFINITY);
    if (hy > 0.0f) top = nextafterf(top, -INFINITY);

    int sx0 = (int)floorf(left / (float)occ->subtile_size);
    int sx1 = (int)floorf(right / (float)occ->subtile_size);
    int sy0 = (int)floorf(bottom / (float)occ->subtile_size);
    int sy1 = (int)floorf(top / (float)occ->subtile_size);

    uint8_t best_cost = 0;
    for (int sy = sy0; sy <= sy1; ++sy) {
        for (int sx = sx0; sx <= sx1; ++sx) {
            if (sx < 0 || sy < 0 || sx >= occ->grid_w || sy >= occ->grid_h) continue;
            const size_t idx = (size_t)sy * (size_t)occ->grid_w + (size_t)sx;
            if (occ->extra_cost_subtiles[idx] > best_cost) best_cost = occ->extra_cost_subtiles[idx];
        }
    }
    return best_cost;
}

void nav_dynamic_occupancy_get_last_stats(nav_dynamic_occupancy_stats_t* out_stats)
{
    if (!out_stats) return;
    *out_stats = g_last_stats;
}
