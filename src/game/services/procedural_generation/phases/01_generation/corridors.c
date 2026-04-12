// Phase 01 / corridors — A* pathfinding + step 5 (carve hallways).
//
// The A* cost function is the main lever for dungeon "style"; penalties come
// from the required map config.

#include <math.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#include "internal.h"

static double heuristic_dist(int x0, int y0, int x1, int y1) {
    double dx = (double)x0 - (double)x1;
    double dy = (double)y0 - (double)y1;
    return sqrt(dx * dx + dy * dy);
}

bool find_path_astar(const Dungeon *d,
                     int sx, int sy,
                     int gx, int gy,
                     const DungeonConfig *cfg,
                     Path *out_path) {
    out_path->cells = NULL;
    out_path->length = 0;
    if (!d) return false;
    const Grid2D *grid = &d->grid;
    int w = grid->width;
    int h = grid->height;
    int max = w * h;

    double *gscore = (double *)malloc((size_t)max * sizeof(double));
    double *fscore = (double *)malloc((size_t)max * sizeof(double));
    int *parent = (int *)malloc((size_t)max * sizeof(int));
    unsigned char *openSet = (unsigned char *)malloc((size_t)max);
    unsigned char *closed = (unsigned char *)malloc((size_t)max);
    int *openList = (int *)malloc((size_t)max * sizeof(int));
    if (!gscore || !fscore || !parent || !openSet || !closed || !openList) {
        free(gscore); free(fscore); free(parent); free(openSet); free(closed); free(openList);
        return false;
    }

    for (int i = 0; i < max; ++i) {
        gscore[i] = 1e30;
        fscore[i] = 1e30;
        parent[i] = -1;
        openSet[i] = 0;
        closed[i] = 0;
    }

    int sidx = sy * w + sx;
    int gidx = gy * w + gx;
    gscore[sidx] = 0.0;
    fscore[sidx] = heuristic_dist(sx, sy, gx, gy);
    openSet[sidx] = 1;
    openList[0] = sidx;
    int openCount = 1;

    static const int dirs[4][2] = { {1,0}, {-1,0}, {0,1}, {0,-1} };

    while (openCount > 0) {
        // Linear scan of the open list for the best fscore. Cheap enough
        // here — we're pathing across tiny grids (<= 100k cells).
        int bestIdx = 0;
        double bestF = fscore[openList[0]];
        for (int i = 1; i < openCount; ++i) {
            int idx = openList[i];
            if (fscore[idx] < bestF) {
                bestF = fscore[idx];
                bestIdx = i;
            }
        }
        int current = openList[bestIdx];
        int cx = current % w;
        int cy = current / w;

        // order of the remaining entries. A swap-with-last optimisation
        // would change tie-breaking: subsequent first-minimum scans would
        // pick a different equal-f node and produce a different A* path.
        for (int s = bestIdx; s < openCount - 1; ++s) {
            openList[s] = openList[s + 1];
        }
        openCount--;
        openSet[current] = 0;
        closed[current] = 1;

        if (current == gidx) {
            int capacity = 16;
            int length = 0;
            CellPos *cells = (CellPos *)malloc((size_t)capacity * sizeof(CellPos));
            int idx = current;
            while (idx >= 0) {
                if (length == capacity) {
                    capacity *= 2;
                    CellPos *tmp = (CellPos *)realloc(cells, (size_t)capacity * sizeof(CellPos));
                    if (!tmp) { free(cells); goto fail; }
                    cells = tmp;
                }
                int x = idx % w;
                int y = idx / w;
                cells[length].x = x;
                cells[length].y = y;
                length++;
                idx = parent[idx];
            }
            // Reconstructed path is end->start; flip it to start->end.
            for (int i = 0; i < length / 2; ++i) {
                CellPos tmp = cells[i];
                cells[i] = cells[length - 1 - i];
                cells[length - 1 - i] = tmp;
            }
            out_path->cells = cells;
            out_path->length = length;
            free(gscore); free(fscore); free(parent); free(openSet); free(closed); free(openList);
            return true;
        }

        for (int di = 0; di < 4; ++di) {
            int nx = cx + dirs[di][0];
            int ny = cy + dirs[di][1];
            if (!grid_in_bounds(grid, nx, ny)) continue;
            // The 1-tile outer margin is always off-limits.
            if (nx == 0 || nx == w - 1 || ny == 0 || ny == h - 1) continue;
            int nidx = ny * w + nx;
            if (closed[nidx]) continue;

            CellType cell = grid_get(grid, nx, ny);
            double penalty = 0.0;
            if (cell == CELL_ROOM) penalty = (double)cfg->room_penalty;
            else if (cell == CELL_NONE) penalty = (double)cfg->empty_penalty;
            else if (cell == CELL_HALL) penalty = (double)cfg->hall_penalty;

            // Empty tile touching a room wall costs extra — nudges hallways
            // to either run along the wall OR give it a gap, not graze it.
            if (cell == CELL_NONE && cfg->near_room_penalty > 0) {
                bool nearRoom = false;
                if (grid_get(grid, nx+1, ny) == CELL_ROOM) nearRoom = true;
                else if (grid_get(grid, nx-1, ny) == CELL_ROOM) nearRoom = true;
                else if (grid_get(grid, nx, ny+1) == CELL_ROOM) nearRoom = true;
                else if (grid_get(grid, nx, ny-1) == CELL_ROOM) nearRoom = true;
                if (nearRoom) penalty += (double)cfg->near_room_penalty;
            }

            // Stepping onto a corner cell of a room is extra-bad; "corner exit"
            // avoidance.
            if (cell == CELL_ROOM && cfg->corner_penalty > 0) {
                if (dungeon_is_room_corner(d, nx, ny)) {
                    penalty += (double)cfg->corner_penalty;
                }
            }

            // Empty tile diagonally adjacent to a room corner also discouraged.
            if (cell == CELL_NONE && cfg->adjacent_to_corner_penalty > 0) {
                static const int corner_dirs[4][2] = { {1,0}, {-1,0}, {0,1}, {0,-1} };
                for (int cdi = 0; cdi < 4; ++cdi) {
                    int rx = nx + corner_dirs[cdi][0];
                    int ry = ny + corner_dirs[cdi][1];
                    if (!grid_in_bounds(grid, rx, ry)) continue;
                    if (grid_get(grid, rx, ry) != CELL_ROOM) continue;
                    if (dungeon_is_room_corner(d, rx, ry)) {
                        penalty += (double)cfg->adjacent_to_corner_penalty;
                        break;
                    }
                }
            }

            // Turn penalty (different inside / outside of a room) — encourages
            // long straight corridors.
            double turnPenalty = 0.0;
            if ((cfg->turn_outside_penalty != 0 || cfg->turn_inside_penalty != 0) &&
                parent[current] >= 0) {
                int px = parent[current] % w;
                int py = parent[current] / w;
                int prevDx = cx - px;
                int prevDy = cy - py;
                int moveDx = nx - cx;
                int moveDy = ny - cy;
                if ((prevDx != 0 || prevDy != 0) &&
                    (moveDx != prevDx || moveDy != prevDy)) {
                    CellType fromCell = grid_get(grid, cx, cy);
                    CellType toCell = cell;
                    bool inside = (fromCell == CELL_ROOM) || (toCell == CELL_ROOM);
                    int baseTurn = inside ? cfg->turn_inside_penalty
                                           : cfg->turn_outside_penalty;
                    if (baseTurn != 0) {
                        turnPenalty = (double)baseTurn;
                    }
                }
            }

            double moveCost = 1.0 + penalty + turnPenalty;
            double tentativeG = gscore[current] + moveCost;
            if (tentativeG >= gscore[nidx]) continue;

            parent[nidx] = current;
            gscore[nidx] = tentativeG;
            fscore[nidx] = tentativeG + heuristic_dist(nx, ny, gx, gy);

            if (!openSet[nidx]) {
                openSet[nidx] = 1;
                openList[openCount++] = nidx;
            }
        }
    }

fail:
    free(gscore); free(fscore); free(parent); free(openSet); free(closed); free(openList);
    return false;
}

// qsort_r-style comparator; edges are sorted by euclidean length before being
// pathed so that short (easy) connections are laid down first and can act as
// shared backbone for later (longer) ones.
static int compare_edges_by_length_ctx(const void *a, const void *b, const Point2D *pts) {
    const Edge *ea = (const Edge *)a;
    const Edge *eb = (const Edge *)b;
    Point2D a0 = pts[ea->u];
    Point2D a1 = pts[ea->v];
    Point2D b0 = pts[eb->u];
    Point2D b1 = pts[eb->v];
    double dax = a0.x - a1.x;
    double day = a0.y - a1.y;
    double dbx = b0.x - b1.x;
    double dby = b0.y - b1.y;
    double d2a = dax * dax + day * day;
    double d2b = dbx * dbx + dby * dby;
    if (d2a < d2b) return -1;
    if (d2a > d2b) return 1;
    return 0;
}

bool dungeon_step5_pathfind(Dungeon *d, const DungeonConfig *cfg) {
    d->paths = NULL;
    d->path_count = 0;
    if (!d->selected_edges || d->selected_edge_count == 0) return true;

    // Sort selected edges by squared Euclidean distance using a stable
    // insertion sort on a scratch copy — must be stable so tied / near-tied
    // edges retain their input order, otherwise A* below picks different
    // equal-length corridors run-to-run.
    Edge *sorted = (Edge *)malloc((size_t)d->selected_edge_count * sizeof(Edge));
    if (!sorted) return false;
    memcpy(sorted, d->selected_edges, (size_t)d->selected_edge_count * sizeof(Edge));

    for (int i = 1; i < d->selected_edge_count; ++i) {
        Edge key = sorted[i];
        int j = i - 1;
        while (j >= 0 &&
               compare_edges_by_length_ctx(&sorted[j], &key, d->points) > 0) {
            sorted[j + 1] = sorted[j];
            j--;
        }
        sorted[j + 1] = key;
    }

    d->paths = (Path *)calloc((size_t)d->selected_edge_count, sizeof(Path));
    if (!d->paths) { free(sorted); return false; }
    int pc = 0;

    for (int i = 0; i < d->selected_edge_count; ++i) {
        Edge e = sorted[i];
        if (e.u >= d->room_count || e.v >= d->room_count) continue;
        Room *rA = &d->rooms[e.u];
        Room *rB = &d->rooms[e.v];
        Point2D cA = room_center(rA);
        Point2D cB = room_center(rB);
        int sx = (int)floor(cA.x);
        int sy = (int)floor(cA.y);
        int gx = (int)floor(cB.x);
        int gy = (int)floor(cB.y);
        Path path;
        if (!find_path_astar(d, sx, sy, gx, gy, cfg, &path)) {
            continue;
        }
        // Carve hallway tiles only where nothing is there yet; don't overwrite
        // room tiles (paths legally pass through rooms en route).
        for (int pi = 0; pi < path.length; ++pi) {
            int x = path.cells[pi].x;
            int y = path.cells[pi].y;
            if (grid_get(&d->grid, x, y) == CELL_NONE) {
                grid_set(&d->grid, x, y, CELL_HALL);
            }
        }
        d->paths[pc++] = path;
    }
    d->path_count = pc;
    free(sorted);
    return true;
}
