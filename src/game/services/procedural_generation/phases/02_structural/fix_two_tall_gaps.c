// Phase 02 / fixTwoTallGaps — fills 2-tall vertical gaps between filled
// cells (and upgrades a subsequently surrounded 1-tile hallway to a room).

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "structural.h"
#include "../../lib/grid.h"

void dungeon_fix_two_tall_vertical_gaps(Dungeon *d) {
    Grid2D *grid = &d->grid;
    if (!grid || !grid->cells) return;
    int w = grid->width;
    int h = grid->height;
    int len = w * h;

    int isFilled(CellType c) {
        return c == CELL_ROOM || c == CELL_HALL;
    }

    // Work on a scratch buffer so the scan sees the original cells rather
    // than its own in-flight updates.
    uint8_t *newCells = (uint8_t *)malloc((size_t)len);
    if (!newCells) return;
    memcpy(newCells, grid->cells, (size_t)len);

    // First pass: detect (filled, empty, empty, filled) vertical stacks and
    // fill the two middle cells. Pick ROOM if either bookend is ROOM, else HALL.
    for (int x = 0; x < w; ++x) {
        for (int y = 1; y < h - 2; ++y) {
            CellType c0 = grid_get(grid, x, y - 1);
            CellType c1 = grid_get(grid, x, y);
            CellType c2 = grid_get(grid, x, y + 1);
            CellType c3 = grid_get(grid, x, y + 2);
            if (isFilled(c0) &&
                c1 == CELL_NONE &&
                c2 == CELL_NONE &&
                isFilled(c3)) {
                CellType fillType = (c0 == c3 ? c0 : CELL_ROOM);
                if (!isFilled(fillType)) {
                    if (c0 == CELL_ROOM || c3 == CELL_ROOM)
                        fillType = CELL_ROOM;
                    else
                        fillType = CELL_HALL;
                }
                int idx = y * w + x;
                newCells[idx] = (uint8_t)fillType;
            }
        }
    }

    // Second pass: any HALL that ended up with ROOM cells directly to its
    // left and right becomes a ROOM cell.
    for (int y = 0; y < h; ++y) {
        for (int x = 1; x < w - 1; ++x) {
            int idxCenter = y * w + x;
            CellType center = (CellType)newCells[idxCenter];
            if (center != CELL_HALL) continue;
            CellType left = (CellType)newCells[y * w + (x - 1)];
            CellType right = (CellType)newCells[y * w + (x + 1)];
            if (left == CELL_ROOM && right == CELL_ROOM) {
                newCells[idxCenter] = (uint8_t)CELL_ROOM;
            }
        }
    }

    memcpy(grid->cells, newCells, (size_t)len);
    free(newCells);
}
