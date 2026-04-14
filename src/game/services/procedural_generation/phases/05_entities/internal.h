// Internal helpers shared between the phase-05 (entities) translation units.
// The public API lives in `entities.h`; this header pulls in context types
// used by context.c / mech.c / drones.c / thieves.c / placement.c.
#ifndef PHASE_05_ENTITIES_INTERNAL_H
#define PHASE_05_ENTITIES_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "../../entities.h"

#ifdef __cplusplus
extern "C" {
#endif

#define MECH_WALL_GID_LEFT    346
#define MECH_WALL_GID_CENTER  347
#define MECH_WALL_GID_RIGHT   348
#define MECH_TRIM_GID_LEFT    463
#define MECH_TRIM_GID_CENTER  466
#define MECH_TRIM_GID_RIGHT   469
#define MECH_CONTAINER_TOP    1048
#define MECH_CONTAINER_BOTTOM 1072

// Plain-wall GID used when scanning for empty north walls.
#define PLACEMENT_PLAIN_WALL  6

// --- Prefab paths (kept centralised so the TMX string output 
#define PREFAB_PLAYER          "../prefabs/player.ent"
#define PREFAB_THIEF           "../prefabs/enemy_thief.ent"
#define PREFAB_MECH            "../prefabs/enemy_mech.ent"
#define PREFAB_SECURITY_SYSTEM "../prefabs/security_system.ent"
#define PREFAB_DRONE           "../prefabs/enemy_drone.ent"
#define PREFAB_SECURITY_NODE   "../prefabs/security_node.ent"
#define PREFAB_HEAT_EXCHANGER  "../prefabs/heat_exchanger.ent"
#define PREFAB_SOLAR_PANEL     "../prefabs/solar_panel.ent"

// --- Shared tile/run helpers ---

// double in [0, 1).
typedef struct {
    uint32_t state;
} PlacementRng;

void placement_rng_init(PlacementRng *r, uint32_t seed);
double placement_rng_next(PlacementRng *r);

// Bitmap of (y*w + x) cells that must NOT get additional entities (door trim
// plus everything the placement itself has claimed so far).
typedef struct {
    unsigned char *bits;
    int len;
} BlockedCells;

void blocked_init(BlockedCells *b, int len);
void blocked_free(BlockedCells *b);
static inline bool blocked_has(const BlockedCells *b, int idx) {
    return idx >= 0 && idx < b->len && b->bits[idx] != 0;
}
static inline void blocked_add(BlockedCells *b, int idx) {
    if (idx >= 0 && idx < b->len) b->bits[idx] = 1;
}

// Pre-computed tile→room lookup + neighbourhood info
typedef struct {
    int w, h;
    const Dungeon *dungeon;
    const Areas *areas;

    // tile_to_room_id[idx] = room id, or -1 if not a room tile.
    int *tile_to_room_id;
    // door_tiles[idx] != 0 for every door cell (for isInteriorFloor).
    unsigned char *door_tiles;

    // Room adjacency derived from doors: room_neighbors[room_id] is an array
    // of connected room ids, `neighbor_count[room_id]` entries.
    int *neighbor_data;      // packed: [ids for room 0][ids for room 1]...
    int *neighbor_offset;    // start index in neighbor_data per room_id
    int *neighbor_count;     // number of neighbours per room_id
    int room_count;          // = areas->room_meta_count
} PlaceCtx;

bool place_ctx_build(PlaceCtx *ctx, const Dungeon *d, const Areas *areas);
void place_ctx_free(PlaceCtx *ctx);

static inline int place_idx(const PlaceCtx *ctx, int x, int y) { return y * ctx->w + x; }
bool place_is_floor(const PlaceCtx *ctx, int x, int y);
bool place_is_interior_floor(const PlaceCtx *ctx, int x, int y);

// --- Shared helpers exposed by context.c ---

// Score for how central a tile is inside any rect of a room's area list.
int place_tile_center_score(int x, int y, const RoomAreaRect *rects, int rect_count);

// Picks a random interior-floor tile inside the given room. The top 30% by
// centre-score becomes the candidate pool; rand chooses within that pool.
// avoid_list entries pull in a squared-distance constraint (used for drones).
typedef struct { int x, y; } PlaceTile;
bool place_pick_floor_tile_in_room(int room_id, const PlaceCtx *ctx, PlacementRng *rng,
                                   const PlaceTile *avoid_list, int avoid_count,
                                   int avoid_min_dist, PlaceTile *out);

// A run of plain-wall tiles along the north side of a room.
typedef struct {
    int row;
    int col_start;
    int length;
    int room_id;
} PlaceWallRun;

// Fill `runs` with every wall run the mech/security/drone spotters care
// about. Caller frees with free(*runs).
int place_find_north_wall_runs(const PlaceCtx *ctx, const BlockedCells *blocked,
                               PlaceWallRun **runs);

// --- Sub-step entry points ---

// mech.c: pick the best north-wall run for the mech alcove and imprint the
// two mech layers + wall patches on the placement output. Returns true if a
// spot was chosen (so the security system can chain off it).
typedef struct {
    int wall_row;
    int wall_col_start;
    int room_id;
} MechSpot;

bool place_choose_mech_spot(const PlaceCtx *ctx, const BlockedCells *blocked,
                            MechSpot *out);
bool place_emit_mech(Dungeon *d, const PlaceCtx *ctx, const MechSpot *mech,
                     BlockedCells *blocked, Placement *out, char *out_name, size_t name_cap);

// security.c: chain from the mech spot to the closest 2-wide wall run in a
// BFS-reachable room.
bool place_emit_security(const PlaceCtx *ctx, const MechSpot *mech,
                         BlockedCells *blocked, const char *mech_name,
                         Placement *out, char *out_name, size_t name_cap);

// drones.c: spawn up to `drone_pairs` drone+node pairs, respecting
// min_tile_distance between spots.
void place_emit_drones(const PlaceCtx *ctx, BlockedCells *blocked,
                       const PlacementOpts *opts, PlacementRng *rng,
                       const char *security_system_name, Placement *out);

// heat_exchangers.c: spawn up to `max_objectives` heat-exchanger entities on
// empty north walls, sharing the same blocked-cell set as drones so spots
// never overlap. No gameplay system consumes these yet.
void place_emit_heat_exchangers(const PlaceCtx *ctx, BlockedCells *blocked,
                                const PlacementOpts *opts, PlacementRng *rng,
                                Placement *out);

// thieves.c: one thief per deadend room, sorted by distance from start.
void place_emit_thieves(const PlaceCtx *ctx, PlacementRng *rng,
                        const PlacementOpts *opts, Placement *out);

// player.c: choose a tile in the start room.
void place_emit_player(const PlaceCtx *ctx, PlacementRng *rng, Placement *out);

// Internal add-entity helper. Returns the new entity pointer (lifetime tied
// to `out->entities`), or NULL on OOM.
PlacedEntity *placement_push_entity(Placement *out);
void placement_push_wall_patch(Placement *out, int x, int y, int gid);
void entity_add_prop_string(PlacedEntity *e, const char *name, const char *value);
void entity_add_prop_int(PlacedEntity *e, const char *name, int32_t value);
void entity_add_prop_float(PlacedEntity *e, const char *name, double value);

// Fill `out_set` with the door-trim cell indices (= cells the placement must
// leave alone when picking wall spots). Allocated internally by the caller;
// this just writes the bit pattern into an existing BlockedCells struct.
void place_build_blocked_wall_cells(const Dungeon *d, const Areas *areas, BlockedCells *out);

#ifdef __cplusplus
}
#endif

#endif // PHASE_05_ENTITIES_INTERNAL_H
