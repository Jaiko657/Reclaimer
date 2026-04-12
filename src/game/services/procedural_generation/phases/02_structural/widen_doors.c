// Phase 02 / widenDoors — widens a 1-tile doorway (hallway flanked by rooms
// above and below) to a 2-tile doorway, as long as the extra tile lines up
// with room cells and doesn't land on a corner.

#include "structural.h"
#include "../../lib/grid.h"

void dungeon_widen_doors(Dungeon *d) {
    Grid2D *grid = &d->grid;
    if (!grid || !grid->cells) return;
    int w = grid->width;
    int h = grid->height;

    // Room-corner test: a room cell is a "corner" if it has empty neighbours
    // on two perpendicular axes.
    int isRoomCorner(int gx, int gy) {
        if (!grid_in_bounds(grid, gx, gy)) return 0;
        if (grid_get(grid, gx, gy) != CELL_ROOM) return 0;
        int isEmpty(int x, int y) {
            return !grid_in_bounds(grid, x, y) || grid_get(grid, x, y) == CELL_NONE;
        }
        int upEmpty = isEmpty(gx, gy - 1);
        int downEmpty = isEmpty(gx, gy + 1);
        int leftEmpty = isEmpty(gx - 1, gy);
        int rightEmpty = isEmpty(gx + 1, gy);
        return (upEmpty && leftEmpty) ||
               (upEmpty && rightEmpty) ||
               (downEmpty && leftEmpty) ||
               (downEmpty && rightEmpty);
    }

    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            if (grid_get(grid, x, y) != CELL_HALL) continue;
            if (y - 1 < 0 || y + 1 >= h) continue;
            if (grid_get(grid, x, y - 1) != CELL_ROOM) continue;
            if (grid_get(grid, x, y + 1) != CELL_ROOM) continue;
            // Refuse to widen if either flanking room tile is a corner: that
            // would create a diagonal doorway.
            if (isRoomCorner(x, y - 1) || isRoomCorner(x, y + 1)) continue;

            // Skip if the hallway is already > 1 tile wide here.
            int wl = x;
            while (wl - 1 >= 0 && grid_get(grid, wl - 1, y) == CELL_HALL) {
                wl--;
            }
            int wr = x;
            while (wr + 1 < w && grid_get(grid, wr + 1, y) == CELL_HALL) {
                wr++;
            }
            int widthNow = wr - wl + 1;
            if (widthNow > 1) continue;

            // Try to carve one adjacent empty cell (prefer left, fall back right).
            int tryExpand(int nx) {
                if (!grid_in_bounds(grid, nx, y)) return 0;
                if (grid_get(grid, nx, y) != CELL_NONE) return 0;
                if (y - 1 >= 0 && y + 1 < h &&
                    grid_get(grid, nx, y - 1) == CELL_ROOM &&
                    grid_get(grid, nx, y + 1) == CELL_ROOM &&
                    !isRoomCorner(nx, y - 1) &&
                    !isRoomCorner(nx, y + 1)) {
                    grid_set(grid, nx, y, CELL_HALL);
                    return 1;
                }
                return 0;
            }

            int widened = 0;
            if (x - 1 >= 0) widened = tryExpand(x - 1);
            if (!widened && x + 1 < w) widened = tryExpand(x + 1);
        }
    }
}
