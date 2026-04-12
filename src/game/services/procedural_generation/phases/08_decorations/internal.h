// Internal plumbing shared across the phase 08 passes
#ifndef PHASES_08_DECORATIONS_INTERNAL_H
#define PHASES_08_DECORATIONS_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "../../areas.h"
#include "../../dungeon.h"
#include "../../entities.h"
#include "../../lib/rng.h"
#include "decorations.h"

#define DECO_TILE_PX        32
#define DECO_RNG_SEED_XOR   0x5ec0deu

typedef struct {
    uint8_t *bits; // w*h bytes; any non-zero value means "in set"
    int w, h;
} TileMask;

typedef struct {
    int w, h;

    // Read-only views of phase inputs.
    const int32_t *walls;       // tiled walls layer (int per tile)
    const uint8_t *cells;       // grid cell types (CellType)
    const RoomAreaRect *rooms;  // sorted by room_id ascending
    int room_count;
    const RoomMeta *room_meta;
    int room_meta_count;
    int *rect_count_by_room_id; // room_meta_count entries

    // Mutable during placement.
    TileMask occupied;
    TileMask door_blocked;

    Decorations *out;
    uint32_t rng;
} DecoState;

// Construction / teardown.
void deco_state_init(DecoState *s,
                     const Dungeon *dungeon,
                     const Areas *areas,
                     const Placement *placement,
                     uint32_t seed,
                     Decorations *out);
void deco_state_free(DecoState *s);

// Append an object to the named layer. All decoration objects are 32x32.
typedef enum {
    DECO_LAYER_COMPUTERS,
    DECO_LAYER_TEACHING,
    DECO_LAYER_BOXES,
    DECO_LAYER_BINS,
} DecoLayer;
void deco_emit(DecoState *s, DecoLayer layer, uint32_t gid, int x_px, int y_px);

bool deco_is_floor_available(const DecoState *s, int idx);
bool deco_is_wallish(const DecoState *s, int x, int y);
bool deco_is_acid_room_rect(const DecoState *s, const RoomAreaRect *rect);

typedef enum { DECO_DIR_HORIZONTAL, DECO_DIR_VERTICAL } DecoDir;
bool deco_wall_is_continuous(const DecoState *s, DecoDir dir,
                             int fixed_axis, int range_start, int range_end);

// TileMask helpers.
bool tm_has(const TileMask *m, int x, int y);
void tm_add(TileMask *m, int x, int y);
bool tm_has_idx(const TileMask *m, int idx);
void tm_add_idx(TileMask *m, int idx);

void deco_place_large_teaching(DecoState *s);
void deco_place_large_computers(DecoState *s);
void deco_place_standard_teaching(DecoState *s);
void deco_place_standard_computers(DecoState *s);
void deco_place_boxes(DecoState *s);
void deco_place_screens(DecoState *s);
void deco_place_side_computers(DecoState *s);
void deco_place_bins(DecoState *s);

// Sorted room index — pass files iterate via
//   for (int i = 0; i < s->room_count; i++) s->rooms[deco_sorted_room(s, i)]
// since s->rooms is already sorted in deco_state_init (by room_id ascending).
// For now it's just the identity mapping.

#endif // PHASES_08_DECORATIONS_INTERNAL_H
