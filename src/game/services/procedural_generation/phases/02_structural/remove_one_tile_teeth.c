// Phase 02 / removeOneTileTeeth — removes single-column "teeth" (two
// vertically stacked filled cells with empty sides and an empty gap below

#include <stdint.h>
#include <stdlib.h>

#include "structural.h"
#include "../../lib/grid.h"

void dungeon_remove_one_tile_teeth(Dungeon *d) {
    Grid2D *grid = &d->grid;
    if (!grid || !grid->cells) return;
    int w = grid->width;
    int h = grid->height;

    int isFilled(CellType c) {
        return c == CELL_ROOM || c == CELL_HALL;
    }

    // Two-phase: collect the cells to clear first (so neighbour tests see the
    // pre-edit grid), then apply the clear.
    unsigned char *clearMask = (unsigned char *)calloc((size_t)w * (size_t)h, 1);
    if (!clearMask) return;

    for (int x = 0; x < w; ++x) {
        for (int y = 1; y < h - 2; ++y) {
            CellType cAbove = grid_get(grid, x, y - 1);
            CellType cHere = grid_get(grid, x, y);
            CellType cBelow1 = grid_get(grid, x, y + 1);
            CellType cBelow2 = grid_get(grid, x, y + 2);
            CellType left = grid_in_bounds(grid, x - 1, y) ? grid_get(grid, x - 1, y) : CELL_NONE;
            CellType right = grid_in_bounds(grid, x + 1, y) ? grid_get(grid, x + 1, y) : CELL_NONE;

            if (isFilled(cAbove) &&
                isFilled(cHere) &&
                cBelow1 == CELL_NONE &&
                isFilled(cBelow2) &&
                !isFilled(left) &&
                !isFilled(right)) {
                int idxAbove = (y - 1) * w + x;
                int idxHere = y * w + x;
                clearMask[idxAbove] = 1;
                clearMask[idxHere] = 1;
            }
        }
    }

    for (int i = 0; i < w * h; ++i) {
        if (clearMask[i]) {
            grid->cells[i] = (uint8_t)CELL_NONE;
        }
    }

    free(clearMask);
}
