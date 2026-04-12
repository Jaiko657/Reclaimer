// Internal helpers shared between phase-06 (export) translation units.
// stays stable so consumers (main.c) don't need to move.
#ifndef PHASE_06_EXPORT_INTERNAL_H
#define PHASE_06_EXPORT_INTERNAL_H

#include <stddef.h>

#include "../../tmx_export.h"

#ifdef __cplusplus
extern "C" {
#endif

// Engine-aligned tileset TSX paths (relative to TMX under assets/maps/).
#define TILESET_TEXTURES_SOURCE "../tilesets/textures.tsx"
#define TILESET_PROPS_SOURCE    "../tilesets/props.tsx"

// Door trim colour-base map. Matches the wall->trim map.tmx used by the engine:
// Orange=444, Red=460, Blue=16.
#define TRIM_BASE_BLUE    16
#define TRIM_BASE_RED    460
#define TRIM_BASE_ORANGE 444
#define BLOCKER_LEFT     851
#define BLOCKER_RIGHT    850
#define MAX_WALL_GID     382

// --- gids.c ---
// Serialise d->tiled_background / d->tiled_walls into comma-separated-value
// strings (one gid per cell, row-major). Caller frees. Returns 0 on success,
// non-zero on allocation failure (both output pointers then NULL).
int export_build_csv_layers(const Dungeon *d,
                            char **out_bg_csv, size_t *out_bg_len,
                            char **out_wall_csv, size_t *out_wall_len);

// --- door_trim.c ---
// Populate left/right blocker expand sets (one bool per wall GID).
void export_build_blocker_sets(unsigned char *left_expand, unsigned char *right_expand);

// Compute the trim GID for a given wall GID + room colour, skipping door
// tiles. Returns 0 if no trim should be placed at this cell.
int export_trim_gid_at_cell(int gx, int gy, int wall_gid, RoomColor color,
                            const DoorAreaRect *doors, int door_count);

// Build the decoration_door_trim layer as a CSV string (same shape as
// the background/walls layers). Returns NULL if trimming is disabled or
// allocation fails. Caller frees.
char *export_build_door_trim_csv(const Dungeon *d, const Areas *areas);

// Build the decoration_door_trim layer as a raw int array (length w*h).
// Entry is 0 when no trim, otherwise the trim GID. Caller free()s.
// Returns NULL if input is invalid or allocation fails.
int *export_build_door_trim_layer(const Dungeon *d, const Areas *areas);

// --- objects.c ---
// Emit the <object> rows for an Areas objectgroup (rooms + doors), bumping
// *next_object_id as IDs are consumed. Caller frees the returned buffer.
char *export_build_areas_objects_xml(const Areas *areas, int *next_object_id, size_t *out_len);

// --- entities.c ---
// Emit door entity + acid emitter <object> rows. Bumps *next_object_id.
// Caller frees. `out_len` is set to the strlen.
char *export_build_entities_xml(const Areas *areas, const DungeonConfig *cfg,
                                const RoomAreaRect **acid_rooms, int acid_room_count,
                                int *next_object_id, size_t *out_len);

// Find all rooms that qualify for the acid-corridor decoration. Caller frees
// the returned array (but the RoomAreaRect pointers still belong to `areas`).
const RoomAreaRect **export_collect_acid_rooms(const Areas *areas, int *out_count);

#ifdef __cplusplus
}
#endif

#endif // PHASE_06_EXPORT_INTERNAL_H
