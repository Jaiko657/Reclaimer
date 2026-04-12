// dungeon.c — object lifecycle for Dungeon (allocate + free). The actual
// generation pipeline lives in phases/01_generation/ and phases/02_structural/.
// Kept here because Dungeon itself is the cross-phase data container and it's
// natural to collocate its constructor/destructor with the public header.

#include "dungeon.h"

#include <stdlib.h>
#include <string.h>

bool dungeon_init_grid(Dungeon *d, int width, int height) {
    if (!d || width <= 0 || height <= 0) return false;
    memset(d, 0, sizeof(*d));
    d->grid.width = width;
    d->grid.height = height;
    size_t n = (size_t)width * (size_t)height;
    d->grid.cells = (uint8_t *)calloc(n, sizeof(uint8_t));
    if (!d->grid.cells) return false;
    return true;
}

void dungeon_free(Dungeon *d) {
    if (!d) return;
    free(d->grid.cells);
    free(d->rooms);
    free(d->points);
    free(d->triangles);
    free(d->edges);
    free(d->mst_edges);
    free(d->selected_edges);
    if (d->paths) {
        for (int i = 0; i < d->path_count; ++i) {
            free(d->paths[i].cells);
        }
    }
    free(d->paths);
    free(d->tiled_background);
    free(d->tiled_walls);
    free(d->bad_hallway_cells);
    memset(d, 0, sizeof(*d));
}
