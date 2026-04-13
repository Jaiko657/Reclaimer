// Entity placement phase. Consumes a finalised Dungeon (grid + tiled layers
// + areas) and produces:
//   - an array of PlacedEntity rows (player/thief/mech/drone/...)
//   - a mech_trim tile layer (w*h GIDs)
//   - a mech_containers tile layer (w*h GIDs)
//   - a list of wall-tile patches (mech alcove overrides)
#ifndef ENTITIES_H
#define ENTITIES_H

#include <stdint.h>
#include <stdbool.h>

#include "dungeon.h"
#include "areas.h"

#ifdef __cplusplus
extern "C" {
#endif

// ----- Entity record -----

typedef enum {
    ENTITY_PROP_NONE = 0,
    ENTITY_PROP_STRING,
    ENTITY_PROP_INT,
    ENTITY_PROP_FLOAT,
} EntityPropType;

typedef struct {
    char name[48];
    EntityPropType type;
    // Only one of these is meaningful per `type`. Strings are truncated to 63
    // chars (plenty for the prefab paths / entity references the placement
    // layer generates).
    char str[64];
    int32_t ival;
    double fval;
} EntityProp;

#define ENTITY_MAX_PROPS 8

typedef struct {
    char name[64];
    char prefab[64];
    // full precision and format at XML-write time.
    double x, y;
    int w, h;
    EntityProp props[ENTITY_MAX_PROPS];
    int prop_count;
} PlacedEntity;

typedef struct {
    int x, y;
    int gid;
} WallPatch;

typedef struct {
    PlacedEntity *entities;
    int entity_count;
    int entity_cap;
    // Both layers have length `w * h` once populated; NULL if placement did
    // not emit them (e.g. no mech alcove found).
    int *mech_trim;
    int *mech_containers;
    WallPatch *walls_patch;
    int walls_patch_count;
    int walls_patch_cap;
    // assertions; not emitted in the TMX directly.
    bool enabled;
    int thief_count;
    bool mech_placed;
    bool security_placed;
    int drone_pairs;
    int objective_count;
    bool player_placed;
} Placement;

typedef struct {
    bool enabled;
    uint32_t seed;
    // maxThieves == -1 means "no cap".
    int max_thieves;
    int drone_pairs;
    int drone_min_tile_distance;
    int max_objectives;
} PlacementOpts;

// Runs the full placement pipeline. `dungeon` must already have tiled layers
// built and areas+room_meta computed. On return, `dungeon->tiled_walls` may
// have been patched in-place (the mech alcove overwrites 3 plain walls), and
// `out` owns all allocations — free via placement_free().
bool place_entities(Dungeon *d, const Areas *areas,
                    const PlacementOpts *opts, Placement *out);

// Release every dynamic allocation owned by a Placement. Safe to call on
// a zero-initialised struct.
void placement_free(Placement *p);

#ifdef __cplusplus
}
#endif

#endif // ENTITIES_H
