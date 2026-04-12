// Phase 04 / tiling orchestrator — walks the final dungeon grid, fills
// `tiled_background` + `tiled_walls` on the Dungeon, then delegates to the
// phase-04 submodules:
//   phases/04_tiled/rules.c        — fix-corners rewrite pass
//   phases/04_tiled/doors.c        — door-tile enumeration
//   phases/04_tiled/decorations.c  — acid/reward floor decorations

#include "tiling.h"
#include "phases/04_tiled/internal.h"

#include <stdlib.h>
#include <string.h>

void build_tiled_layers(Dungeon *d,
                        bool show_room_vertical_walls,
                        bool show_room_side_walls,
                        bool show_doors,
                        bool fix_corners,
                        bool add_acid_danger_rooms,
                        bool add_reward_deadend,
                        const Areas *areas) {
    if (!d || !d->grid.cells) return;
    const Grid2D *g = &d->grid;
    int w = g->width;
    int h = g->height;
    int len = w * h;

    free(d->tiled_background);
    free(d->tiled_walls);
    d->tiled_background = (int *)calloc((size_t)len, sizeof(int));
    d->tiled_walls = (int *)calloc((size_t)len, sizeof(int));
    if (!d->tiled_background || !d->tiled_walls) {
        free(d->tiled_background); d->tiled_background = NULL;
        free(d->tiled_walls); d->tiled_walls = NULL;
        return;
    }

    int *background = d->tiled_background;
    int *wall_layer = d->tiled_walls;

    // --- Background floors ---
    for (int i = 0; i < len; ++i) {
        CellType c = (CellType)g->cells[i];
        if (c == CELL_ROOM) background[i] = TILED_ROOM_FLOOR_GID;
        else if (c == CELL_HALL) background[i] = TILED_HALL_FLOOR_GID;
    }

    // --- Floor decorations (acid corridors, reward deadends) ---
    if (add_acid_danger_rooms)
        tiled_apply_acid_danger_rooms(background, w, h, areas);
    if (add_reward_deadend)
        tiled_apply_reward_deadend(background, w, h, areas);

    // --- Walls ---
    int *wallOverlay = (int *)calloc((size_t)len, sizeof(int));
    int *sideOverlay = (int *)calloc((size_t)len, sizeof(int));
    if (!wallOverlay || !sideOverlay) {
        free(wallOverlay); free(sideOverlay);
        return;
    }
    #define IDX(x,y) ((y) * w + (x))

    // Vertical (horizontal-run) walls: rooms get a WALL_GID one row above
    // and below every top/bottom edge cell.
    if (show_room_vertical_walls) {
        for (int yy = 0; yy < h; ++yy) {
            for (int xx = 0; xx < w; ++xx) {
                if (grid_get(g, xx, yy) != CELL_ROOM) continue;
                CellType up = (yy - 1 >= 0) ? grid_get(g, xx, yy - 1) : CELL_NONE;
                CellType down = (yy + 1 < h) ? grid_get(g, xx, yy + 1) : CELL_NONE;
                if (up != CELL_ROOM) {
                    int i = IDX(xx, yy - 1);
                    if (i >= 0 && i < len && wallOverlay[i] == 0) wallOverlay[i] = TILED_WALL_GID;
                }
                if (down != CELL_ROOM) {
                    int i = IDX(xx, yy + 1);
                    if (i >= 0 && i < len && wallOverlay[i] == 0) wallOverlay[i] = TILED_WALL_GID;
                }
            }
        }
    }

    if (show_room_side_walls) {
        // Right edges: left-facing wall.
        for (int yy = 0; yy < h; ++yy) {
            for (int xx = 0; xx < w; ++xx) {
                if (grid_get(g, xx, yy) != CELL_ROOM) continue;
                int rx = xx + 1;
                CellType rightNeighbor = (rx >= 0 && rx < w) ? grid_get(g, rx, yy) : CELL_NONE;
                if (rightNeighbor == CELL_ROOM || rightNeighbor == CELL_HALL) continue;
                int i = IDX(xx, yy);
                if (sideOverlay[i] == 0) {
                    sideOverlay[i] = TILED_SIDE_WALL_LEFT_GID;
                    wall_layer[i] = TILED_SIDE_WALL_LEFT_GID;
                }
            }
        }
        // Left edges: right-facing or corner when they collide with right-edge.
        for (int yy = 0; yy < h; ++yy) {
            for (int xx = 0; xx < w; ++xx) {
                if (grid_get(g, xx, yy) != CELL_ROOM) continue;
                int lx = xx - 1;
                CellType leftNeighbor = (lx >= 0 && lx < w) ? grid_get(g, lx, yy) : CELL_NONE;
                if (leftNeighbor == CELL_ROOM || leftNeighbor == CELL_HALL) continue;
                int i = IDX(xx, yy);
                int existing = sideOverlay[i];
                if (existing == 0) {
                    sideOverlay[i] = TILED_SIDE_WALL_RIGHT_GID;
                    wall_layer[i] = TILED_SIDE_WALL_RIGHT_GID;
                } else if (existing == TILED_SIDE_WALL_LEFT_GID) {
                    sideOverlay[i] = TILED_SIDE_WALL_CORNER_GID;
                    wall_layer[i] = TILED_SIDE_WALL_CORNER_GID;
                }
            }
        }
    }

    // Merge horizontal walls into wall_layer wherever side walls didn't claim it.
    for (int i = 0; i < len; ++i) {
        if (wall_layer[i] == 0) {
            wall_layer[i] = wallOverlay[i] ? wallOverlay[i] : sideOverlay[i];
        }
    }

    if (fix_corners) {
        tiled_fix_corners_pass(wall_layer, w, h);
    }

    // --- Doors overlay (always last, so they sit on top of the fix-corners
    // rewrite results) ---
    if (show_doors) {
        int door_count = 0;
        TiledDoorTile *doors = tiled_compute_doors(d, &door_count);
        if (doors) {
            for (int i = 0; i < door_count; ++i) {
                int idx = IDX(doors[i].x, doors[i].y);
                int gid = 0;
                if (doors[i].type == 1) gid = TILED_TILE_DOOR_SINGLE;
                else if (doors[i].type == 2) gid = TILED_TILE_DOOR_DOUBLE_LEFT;
                else if (doors[i].type == 3) gid = TILED_TILE_DOOR_DOUBLE_RIGHT;
                if (idx >= 0 && idx < len && gid > 0) {
                    wall_layer[idx] = gid;
                }
            }
            free(doors);
        }
    }

    free(wallOverlay);
    free(sideOverlay);
    #undef IDX
}
