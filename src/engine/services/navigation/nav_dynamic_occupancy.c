#include "engine/services/navigation/nav_dynamic_occupancy.h"

#include "engine/ecs/ecs_core.h"
#include "engine/ecs/ecs_engine.h"
#include "engine/services/room_entity_map/room_entity_map.h"
#include "engine/world/world_areas.h"
#include "engine/world/world_query.h"
#include "game/ecs/ecs_game.h"

#include <float.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

static nav_dynamic_occupancy_stats_t g_last_stats = {0};
static const uint8_t NAV_DYNAMIC_ENTITY_COST = 100u;
static unsigned char* g_seen_scratch = NULL;
static size_t g_seen_scratch_cap = 0;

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

static void nav_dynamic_stats_store(const nav_dynamic_occupancy_t* occ)
{
    if (!occ) {
        g_last_stats = (nav_dynamic_occupancy_stats_t){0};
        return;
    }

    g_last_stats = (nav_dynamic_occupancy_stats_t){
        .valid = occ->extra_cost_subtiles != NULL,
        .self_entity_idx = occ->self_entity_idx,
        .nav_room_id = occ->nav_room_id,
        .nav_exit_room_id = occ->nav_exit_room_id,
        .candidate_count = occ->candidate_count,
        .blocker_count = occ->blocker_count,
        .stamped_subtiles = occ->stamped_subtiles,
    };
}

void nav_dynamic_occupancy_init(nav_dynamic_occupancy_t* occ)
{
    if (!occ) return;
    memset(occ, 0, sizeof(*occ));
    occ->self_entity_idx = -1;
    occ->nav_room_id = -1;
    occ->nav_exit_room_id = -1;
}

void nav_dynamic_occupancy_reset(nav_dynamic_occupancy_t* occ)
{
    if (!occ) return;
    free(occ->extra_cost_subtiles);
    nav_dynamic_occupancy_init(occ);
}

static void nav_dynamic_stamp_entity(nav_dynamic_occupancy_t* occ, int idx)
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

static void nav_dynamic_consider_entity(nav_dynamic_occupancy_t* occ, int idx, unsigned char* seen)
{
    const ComponentMask req = CMP_MASK(CMP_POS) | CMP_MASK(CMP_COL) | CMP_MASK(CMP_PHYS_BODY);
    if (idx < 0 || idx >= ECS_MAX_ENTITIES) return;
    if (seen[idx]) return;
    seen[idx] = 1;
    if (!ecs_alive_idx(idx)) return;
    if (idx == occ->self_entity_idx) return;
    /* The player is a navigation target, not an obstacle. Leaving the player
       out of the dynamic cost field keeps exact-point chase goals valid. */
    if ((ecs_mask[idx] & CMP_MASK(CMP_PLAYER)) != 0) return;
    if ((ecs_mask[idx] & req) != req) return;
    if (!cmp_phys_body[idx].created) return;
    if (cmp_col[idx].hx <= 0.0f || cmp_col[idx].hy <= 0.0f) return;
    if (!nav_dynamic_scope_allows_entity_center(occ->nav_room_id, occ->nav_exit_room_id, idx)) return;

    occ->candidate_count++;
    nav_dynamic_stamp_entity(occ, idx);
}

bool nav_dynamic_occupancy_build(nav_dynamic_occupancy_t* occ,
                                 int self_entity_idx,
                                 int nav_room_id,
                                 int nav_exit_room_id)
{
    if (!occ) return false;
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

    int tiles_w = 0;
    int tiles_h = 0;
    const int ss = world_subtile_size();
    const int tile_px = world_tile_size();
    if (ss <= 0 || tile_px <= 0 || tile_px % ss != 0) {
        nav_dynamic_stats_store(NULL);
        return false;
    }
    if (!world_size_tiles(&tiles_w, &tiles_h)) {
        nav_dynamic_stats_store(NULL);
        return false;
    }

    const int subtiles_per_tile = tile_px / ss;
    const int grid_w = tiles_w * subtiles_per_tile;
    const int grid_h = tiles_h * subtiles_per_tile;
    if (grid_w <= 0 || grid_h <= 0) {
        nav_dynamic_stats_store(NULL);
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
            return false;
        }
        extra_costs = p;
    }
    if (!extra_costs) {
        nav_dynamic_stats_store(NULL);
        return false;
    }
    memset(extra_costs, 0, count);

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
        return true;
    }

    bool used_room_map = false;
    if (nav_room_id >= 0) {
        const room_entity_list_t* list = room_entity_map_get(nav_room_id);
        if (list) {
            used_room_map = true;
            for (int i = 0; i < list->count; ++i) {
                nav_dynamic_consider_entity(occ, list->entity_idx[i], seen);
            }
        }
    }
    if (nav_exit_room_id >= 0 && nav_exit_room_id != nav_room_id) {
        const room_entity_list_t* list = room_entity_map_get(nav_exit_room_id);
        if (list) {
            used_room_map = true;
            for (int i = 0; i < list->count; ++i) {
                nav_dynamic_consider_entity(occ, list->entity_idx[i], seen);
            }
        }
    }

    if (!used_room_map) {
        for (int idx = 0; idx < ECS_MAX_ENTITIES; ++idx) {
            nav_dynamic_consider_entity(occ, idx, seen);
        }
    }

    nav_dynamic_stats_store(occ);
    return true;
}

uint8_t nav_dynamic_occupancy_rect_cost(const nav_dynamic_occupancy_t* occ,
                                        float cx, float cy,
                                        float hx, float hy)
{
    if (!occ || !occ->extra_cost_subtiles || occ->grid_w <= 0 || occ->grid_h <= 0 || occ->subtile_size <= 0) {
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
