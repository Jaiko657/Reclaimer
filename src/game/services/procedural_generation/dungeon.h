#ifndef DUNGEON_H
#define DUNGEON_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

#include "lib/rng.h"
#include "lib/grid.h"
#include "lib/geometry.h"

typedef enum {
    GENERATE_STATUS_SUCCESS = 0,
    GENERATE_STATUS_INVALID_REQUEST,
    GENERATE_STATUS_POST_GENERATION_MAX_ATTEMPTS,
    GENERATE_STATUS_POST_STRUCTURAL_MAX_ATTEMPTS,
    GENERATE_STATUS_POST_PLACEMENT_MAX_ATTEMPTS,
    GENERATE_STATUS_TMX_EXPORT_FAILED,
    GENERATE_STATUS_INTERNAL_ERROR,
} GenerateStatus;

const char *generate_status_string(GenerateStatus status);

// ----- High level config -----

typedef struct {
    int width;
    int height;
    int room_count;
    int room_min_w;
    int room_max_w;
    int room_min_h;
    int room_max_h;
    double extra_edge_prob;

    // Penalties (A* costs)
    int room_penalty;
    int empty_penalty;
    int hall_penalty;
    int near_room_penalty;
    int turn_outside_penalty;
    int turn_inside_penalty;
    int corner_penalty;
    // penalties.adjacentToCorner field; drives "corner-exit" avoidance.
    int adjacent_to_corner_penalty;

    // Post-generation toggles
    bool widen_doors;
    bool join_rooms;
    bool expand_rooms;
    bool fix_two_tall_gaps;
    bool fix_one_tile_teeth;
    bool place_doors;

    // Tiled / walls
    bool show_room_vertical_walls;
    bool show_room_side_walls;
    bool fix_corners;

    // Post-placement wall strut decoration (phase 07).
    bool place_struts;
    // Phase 08 room decorations (computers / teaching / boxes / screens / bins).
    bool place_decorations;
    // Phase 09 item scatter (small junk props near room edges).
    bool place_items;

    // TMX export: add door entities layer
    bool add_doors;
    // TMX export: add decoration_door_trim layer (room-colored trim at doors)
    bool add_door_trim;

    // Floor decoration: acid danger corridor pattern on single-rect red corridors
    bool add_acid_danger_rooms;
    // Floor decoration: fill deadend rooms connected to red corridor with GID 70
    bool add_reward_deadend;
    // Post-placement extraction portal alcove attached to the start room.
    bool add_extraction_portal;

    // Game-entity placement options.
    bool place_game_entities;
    int max_thieves;
    // Max drone+security_node pairs.
    int max_drones;
    int drone_min_tile_distance;
    // Max heat_exchanger objective entities placed on empty back walls.
    int max_objectives;

    // Seed fix behaviour
    bool seed_fix_post_generation;
    bool seed_fix_post_structural;
    bool seed_fix_post_placement;
    double seed_fix_max_seconds; // unused — retry budget is attempt-count, not wall-clock
    int seed_fix_max_attempts;   // deterministic retry budget

    // Base numeric seed (already hashed from input string).
    uint32_t seed;
} DungeonConfig;

// ----- Dungeon state -----
// Point2D / Room / Edge / Triangle / CellPos / Path all come from lib/geometry.h

typedef struct {
    Grid2D grid;

    Room *rooms;
    int room_count;
    int room_capacity;

    Point2D *points;
    int point_count;

    Triangle *triangles;
    int triangle_count;

    Edge *edges;
    int edge_count;

    Edge *mst_edges;
    int mst_edge_count;

    Edge *selected_edges;
    int selected_edge_count;

    Path *paths;
    int path_count;

    // Simple flag: any room has a corner-exit hallway touching it (precomputed).
    bool has_bad_corner_rooms;

    // Cells belonging to invalid hallway components (size >= 3 after flood
    // fill). Stored as packed (y*grid.width + x) indices, populated by
    // dungeon_compute_bad_hallway_cells() after a successful post-structural
    // pass. Only used by debug tooling — not part of TMX export.
    int *bad_hallway_cells;
    int bad_hallway_cell_count;
    int bad_hallway_cell_capacity;

    // Background + wall layers for TMX export (length = grid.width * grid.height).
    int *tiled_background;
    int *tiled_walls;
} Dungeon;

typedef struct {
    int post_generation_failures;
    int post_structural_failures;
    int post_placement_failures;
    GenerateStatus status;
} SeedFixStats;

// Core generation API – single pass, no seed-fix loop.
bool dungeon_generate(Dungeon *d, const DungeonConfig *cfg);

// High-level regenerate with a seed-fix loop and structural fixes.
// Takes the initial config (including base seed), applies post-generation /
// post-structural validation and structural fixes, retries with successive
// seeds until success or budget exhaustion, and returns the effective numeric
// seed that produced the final dungeon.
GenerateStatus dungeon_regenerate(Dungeon *d, const DungeonConfig *base_cfg, uint32_t *out_effective_seed);

// Allocate/fill grid cells buffer inside Dungeon to size (width+2) x (height+2).
bool dungeon_init_grid(Dungeon *d, int width, int height);

// Free all heap allocations in Dungeon.
void dungeon_free(Dungeon *d);

// Validation helpers (pre/post rules, bad hallway detection).
void dungeon_compute_bad_corner_rooms(Dungeon *d);
bool dungeon_has_corner_exit_rooms(const Dungeon *d);
bool dungeon_has_invalid_hallway_components(const Dungeon *d);

// Populate d->bad_hallway_cells with every cell that belongs to a hallway
// component of size >= 3 (. Safe to call
// multiple times; previous contents are discarded.
void dungeon_compute_bad_hallway_cells(Dungeon *d);
void dungeon_get_last_seed_fix_stats(SeedFixStats *out);

// Reset all hallway tiles back to none, leaving rooms intact. Used by the
// repair-by-repath logic to retry pathfinding with stronger penalties on
// the same room/edge graph (.
void dungeon_clear_carved_hallways(Dungeon *d);

// Re-pathfind hallways with progressively stronger corner / adjacent-to-corner
// penalties to try to eliminate corner-exit rooms without re-rolling the seed.
// Returns true if no bad corner rooms remain after repair (or if there were
bool dungeon_try_repair_corner_exits_by_repath(
    Dungeon *d,
    const DungeonConfig *cfg,
    int max_passes);

// Post-generation structural fixer operations (mutate dungeon grid).
// Returns true if any change was made (for iterative application).
bool dungeon_expand_rooms_along_straight_corridors(Dungeon *d);
void dungeon_join_rooms(Dungeon *d);
void dungeon_widen_doors(Dungeon *d);
void dungeon_fix_two_tall_vertical_gaps(Dungeon *d);
void dungeon_remove_one_tile_teeth(Dungeon *d);

#endif // DUNGEON_H
