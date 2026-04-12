// Internal helpers shared between phase-04 (tiled) translation units.
// (rules, doors, decorations, orchestrator).
#ifndef PHASE_04_TILED_INTERNAL_H
#define PHASE_04_TILED_INTERNAL_H

#include <stdbool.h>

#include "../../tiling.h"

#ifdef __cplusplus
extern "C" {
#endif

#define TILED_ROOM_FLOOR_GID        72
#define TILED_HALL_FLOOR_GID        71
#define TILED_WALL_GID              6
#define TILED_SIDE_WALL_LEFT_GID    84
#define TILED_SIDE_WALL_RIGHT_GID   76
#define TILED_SIDE_WALL_CORNER_GID  69

// Props / doors
#define TILED_TILE_DOOR_SINGLE        1332
#define TILED_TILE_DOOR_DOUBLE_LEFT   1212
#define TILED_TILE_DOOR_DOUBLE_RIGHT  1213

// rules.c — run the fix-corners rewrite rules until a fixed point.
void tiled_fix_corners_pass(int *wall_layer, int w, int h);

// doors.c — enumerate horizontal door tiles (between two rooms).
// Caller free()s the returned array.
typedef struct {
    int x, y;
    int type; // 1 = single, 2 = doubleLeft, 3 = doubleRight
} TiledDoorTile;
TiledDoorTile *tiled_compute_doors(const Dungeon *d, int *out_count);

// decorations.c — acid corridors + reward deadend fills on the background.
void tiled_apply_acid_danger_rooms(int *background, int w, int h, const Areas *areas);
void tiled_apply_reward_deadend(int *background, int w, int h, const Areas *areas);

#ifdef __cplusplus
}
#endif

#endif // PHASE_04_TILED_INTERNAL_H
