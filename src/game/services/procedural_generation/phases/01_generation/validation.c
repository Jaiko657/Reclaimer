// Phase 01 / validation — bad-corner detection + invalid-hallway-component

#include <stdbool.h>
#include <stdlib.h>

#include "internal.h"

bool dungeon_is_room_corner(const Dungeon *d, int x, int y) {
    if (!d || !d->rooms || d->room_count == 0) return false;
    for (int ri = 0; ri < d->room_count; ++ri) {
        const Room *r = &d->rooms[ri];
        int xmin = room_x_min(r);
        int xmax = room_x_max(r) - 1;
        int ymin = room_y_min(r);
        int ymax = room_y_max(r) - 1;
        if ((x == xmin || x == xmax) && (y == ymin || y == ymax)) {
            return true;
        }
    }
    return false;
}

// Scans every hallway tile and flags the dungeon if any hallway tile sits
// 4-adjacent to a room corner cell (the "corner exit" pattern).
void dungeon_compute_bad_corner_rooms(Dungeon *d) {
    d->has_bad_corner_rooms = false;
    if (!d || !d->rooms || d->room_count == 0) return;
    const Grid2D *g = &d->grid;
    for (int y = 0; y < g->height; ++y) {
        for (int x = 0; x < g->width; ++x) {
            if (grid_get(g, x, y) != CELL_HALL) continue;
            int nx[4] = { x + 1, x - 1, x, x };
            int ny[4] = { y, y, y + 1, y - 1 };
            for (int k = 0; k < 4; ++k) {
                int rx = nx[k];
                int ry = ny[k];
                if (!grid_in_bounds(g, rx, ry)) continue;
                if (grid_get(g, rx, ry) != CELL_ROOM) continue;
                for (int ri = 0; ri < d->room_count; ++ri) {
                    const Room *r = &d->rooms[ri];
                    if (rx >= room_x_min(r) && rx < room_x_max(r) &&
                        ry >= room_y_min(r) && ry < room_y_max(r)) {
                        bool is_corner =
                            (rx == room_x_min(r) || rx == room_x_max(r) - 1) &&
                            (ry == room_y_min(r) || ry == room_y_max(r) - 1);
                        if (is_corner) {
                            d->has_bad_corner_rooms = true;
                            return;
                        }
                    }
                }
            }
        }
    }
}

bool dungeon_has_corner_exit_rooms(const Dungeon *d) {
    if (!d) return false;
    return d->has_bad_corner_rooms;
}

// Walks the 4-connected hallway flood used by
// dungeon_has_invalid_hallway_components and collects every cell that sits in
// a component of size >= 3 into d->bad_hallway_cells. Only consumed by debug
// overlays.
void dungeon_compute_bad_hallway_cells(Dungeon *d) {
    if (!d) return;
    d->bad_hallway_cell_count = 0;
    const Grid2D *g = &d->grid;
    int w = g->width;
    int h = g->height;
    int total = w * h;
    if (total <= 0) return;

    bool *visited = (bool *)calloc((size_t)total, sizeof(bool));
    int *queue = (int *)malloc((size_t)total * sizeof(int));
    int *component = (int *)malloc((size_t)total * sizeof(int));
    if (!visited || !queue || !component) {
        free(visited); free(queue); free(component); return;
    }

    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            int idx0 = y * w + x;
            if (visited[idx0]) continue;
            if (grid_get(g, x, y) != CELL_HALL) continue;

            int qhead = 0, qtail = 0, comp_len = 0;
            queue[qtail++] = idx0;
            visited[idx0] = true;
            while (qhead < qtail) {
                int idx = queue[qhead++];
                component[comp_len++] = idx;
                int cx = idx % w;
                int cy = idx / w;
                static const int dirs[4][2] = { {1,0}, {-1,0}, {0,1}, {0,-1} };
                for (int di = 0; di < 4; ++di) {
                    int nx = cx + dirs[di][0];
                    int ny = cy + dirs[di][1];
                    if (!grid_in_bounds(g, nx, ny)) continue;
                    if (grid_get(g, nx, ny) != CELL_HALL) continue;
                    int nidx = ny * w + nx;
                    if (visited[nidx]) continue;
                    visited[nidx] = true;
                    queue[qtail++] = nidx;
                }
            }

            if (comp_len >= 3) {
                int need = d->bad_hallway_cell_count + comp_len;
                if (need > d->bad_hallway_cell_capacity) {
                    int nc = d->bad_hallway_cell_capacity > 0
                        ? d->bad_hallway_cell_capacity * 2
                        : 16;
                    while (nc < need) nc *= 2;
                    int *np = (int *)realloc(d->bad_hallway_cells,
                                             (size_t)nc * sizeof(int));
                    if (!np) { free(visited); free(queue); free(component); return; }
                    d->bad_hallway_cells = np;
                    d->bad_hallway_cell_capacity = nc;
                }
                for (int k = 0; k < comp_len; ++k) {
                    d->bad_hallway_cells[d->bad_hallway_cell_count++] =
                        component[k];
                }
            }
        }
    }

    free(visited);
    free(queue);
    free(component);
}

bool dungeon_has_invalid_hallway_components(const Dungeon *d) {
    if (!d) return false;
    const Grid2D *g = &d->grid;
    int w = g->width;
    int h = g->height;
    bool *visited = (bool *)calloc((size_t)w * (size_t)h, sizeof(bool));
    if (!visited) return false;
    bool result = false;

    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            if (grid_get(g, x, y) != CELL_HALL) continue;
            int idx0 = y * w + x;
            if (visited[idx0]) continue;

            int qcap = 16;
            int qlen = 0;
            int *qx = (int *)malloc((size_t)qcap * sizeof(int));
            int *qy = (int *)malloc((size_t)qcap * sizeof(int));
            if (!qx || !qy) { free(qx); free(qy); free(visited); return false; }
            qx[qlen] = x;
            qy[qlen] = y;
            qlen++;
            visited[idx0] = true;
            int comp_size = 0;

            while (qlen > 0) {
                int cx = qx[qlen - 1];
                int cy = qy[qlen - 1];
                qlen--;
                comp_size++;
                static const int dirs[4][2] = { {1,0}, {-1,0}, {0,1}, {0,-1} };
                for (int di = 0; di < 4; ++di) {
                    int nx = cx + dirs[di][0];
                    int ny = cy + dirs[di][1];
                    if (!grid_in_bounds(g, nx, ny)) continue;
                    if (grid_get(g, nx, ny) != CELL_HALL) continue;
                    int nidx = ny * w + nx;
                    if (visited[nidx]) continue;
                    visited[nidx] = true;
                    if (qlen == qcap) {
                        qcap *= 2;
                        int *nqx = (int *)realloc(qx, (size_t)qcap * sizeof(int));
                        if (!nqx) {
                            free(qy); free(visited);
                            return false;
                        }
                        qx = nqx;
                        int *nqy = (int *)realloc(qy, (size_t)qcap * sizeof(int));
                        if (!nqy) {
                            free(qx); free(visited);
                            return false;
                        }
                        qy = nqy;
                    }
                    qx[qlen] = nx;
                    qy[qlen] = ny;
                    qlen++;
                }
            }
            free(qx);
            free(qy);
            if (comp_size >= 3) {
                result = true;
                goto done;
            }
        }
    }

done:
    free(visited);
    return result;
}
