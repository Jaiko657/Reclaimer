// Phase 02 / joinRooms — converts narrow 1-tile hallway runs sandwiched
// between two rooms into room cells, merging the two rooms visually.

#include <stdlib.h>

#include "structural.h"
#include "../../lib/grid.h"

void dungeon_join_rooms(Dungeon *d) {
    Grid2D *grid = &d->grid;
    if (!grid || !grid->cells) return;
    int w = grid->width;
    int h = grid->height;

    int max = w * h;
    unsigned char *visited = (unsigned char *)calloc((size_t)max, 1);
    if (!visited) return;

    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            if (grid_get(grid, x, y) != CELL_HALL) continue;
            // Must have a room immediately to the left and right.
            if (x - 1 < 0 || x + 1 >= w) continue;
            if (grid_get(grid, x - 1, y) != CELL_ROOM) continue;
            if (grid_get(grid, x + 1, y) != CELL_ROOM) continue;
            int idx0 = y * w + x;
            if (visited[idx0]) continue;

            // Grow the join column upward / downward while both flanks stay
            // room cells.
            int top = y;
            while (top - 1 >= 0 &&
                   grid_get(grid, x - 1, top - 1) == CELL_ROOM &&
                   grid_get(grid, x + 1, top - 1) == CELL_ROOM) {
                top--;
            }

            int bottom = y;
            while (bottom + 1 < h &&
                   grid_get(grid, x - 1, bottom + 1) == CELL_ROOM &&
                   grid_get(grid, x + 1, bottom + 1) == CELL_ROOM) {
                bottom++;
            }

            for (int yy = top; yy <= bottom; ++yy) {
                visited[yy * w + x] = 1;
                grid_set(grid, x, yy, CELL_ROOM);
            }
        }
    }

    free(visited);
}
