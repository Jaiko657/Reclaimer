#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    int self_entity_idx;
    int nav_room_id;
    int nav_exit_room_id;
    int grid_w;
    int grid_h;
    int subtile_size;
    int candidate_count;
    int blocker_count;
    int stamped_subtiles;
    unsigned char* extra_cost_subtiles;
    const void* room_cache;
    const void* exit_room_cache;
    bool self_blocks_nav_room;
    bool self_blocks_exit_room;
    int self_sx0;
    int self_sx1;
    int self_sy0;
    int self_sy1;
} nav_dynamic_occupancy_t;

typedef struct {
    bool valid;
    int self_entity_idx;
    int nav_room_id;
    int nav_exit_room_id;
    int candidate_count;
    int blocker_count;
    int stamped_subtiles;
} nav_dynamic_occupancy_stats_t;

void nav_dynamic_occupancy_init(nav_dynamic_occupancy_t* occ);
void nav_dynamic_occupancy_reset(nav_dynamic_occupancy_t* occ);
bool nav_dynamic_occupancy_build(nav_dynamic_occupancy_t* occ,
                                 int self_entity_idx,
                                 int nav_room_id,
                                 int nav_exit_room_id);
uint8_t nav_dynamic_occupancy_rect_cost(const nav_dynamic_occupancy_t* occ,
                                        float cx, float cy,
                                        float hx, float hy);
void nav_dynamic_occupancy_get_last_stats(nav_dynamic_occupancy_stats_t* out_stats);

/* Debug iteration — calls fn for every geometry-ready subtile in all room caches.
   world_x/y is the top-left corner of the subtile in world pixels.
   subtile_px is the subtile size. count is the occupancy count (0 = walkable but empty). */
typedef void (*nav_dynamic_debug_tile_fn)(float world_x, float world_y,
                                          int subtile_px,
                                          uint8_t in_room_mask,
                                          uint16_t occupancy_count,
                                          void* user);
void nav_dynamic_occupancy_debug_iterate(nav_dynamic_debug_tile_fn fn, void* user);
