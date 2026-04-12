// Phase 04 / doors — detect horizontal door tiles (hallway cells with a room
// above and below). Single-wide cells produce one `type=1` entry; two-wide
// cells produce a `type=2` + `type=3` pair.

#include <stdlib.h>

#include "internal.h"

TiledDoorTile *tiled_compute_doors(const Dungeon *d, int *out_count) {
    *out_count = 0;
    const Grid2D *g = &d->grid;
    int w = g->width;
    int h = g->height;
    int cap = 32;
    TiledDoorTile *doors = (TiledDoorTile *)malloc((size_t)cap * sizeof(TiledDoorTile));
    if (!doors) return NULL;
    int len = w * h;
    unsigned char *visited = (unsigned char *)calloc((size_t)len, 1);
    if (!visited) {
        free(doors);
        return NULL;
    }

    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            if (grid_get(g, x, y) != CELL_HALL) continue;
            if (y - 1 < 0 || y + 1 >= h) continue;
            if (grid_get(g, x, y - 1) != CELL_ROOM) continue;
            if (grid_get(g, x, y + 1) != CELL_ROOM) continue;

            int wl = x;
            while (wl - 1 >= 0 && grid_get(g, wl - 1, y) == CELL_HALL) wl--;
            int wr = x;
            while (wr + 1 < w && grid_get(g, wr + 1, y) == CELL_HALL) wr++;
            int width = wr - wl + 1;
            if (width < 1 || width > 2) continue;

            int rowIndex = y * w + wl;
            if (visited[rowIndex]) continue;
            visited[rowIndex] = 1;

            if (width == 1) {
                if (*out_count == cap) {
                    cap *= 2;
                    TiledDoorTile *tmp = (TiledDoorTile *)realloc(doors, (size_t)cap * sizeof(TiledDoorTile));
                    if (!tmp) { free(doors); free(visited); return NULL; }
                    doors = tmp;
                }
                doors[*out_count].x = wl;
                doors[*out_count].y = y;
                doors[*out_count].type = 1;
                (*out_count)++;
            } else if (width == 2) {
                if (*out_count + 2 > cap) {
                    cap *= 2;
                    TiledDoorTile *tmp = (TiledDoorTile *)realloc(doors, (size_t)cap * sizeof(TiledDoorTile));
                    if (!tmp) { free(doors); free(visited); return NULL; }
                    doors = tmp;
                }
                doors[*out_count].x = wl;
                doors[*out_count].y = y;
                doors[*out_count].type = 2;
                (*out_count)++;
                doors[*out_count].x = wr;
                doors[*out_count].y = y;
                doors[*out_count].type = 3;
                (*out_count)++;
            }
        }
    }
    free(visited);
    return doors;
}
