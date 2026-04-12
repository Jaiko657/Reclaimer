// Phase 02 / expand_rooms — widens rooms one column/row where a straight
// corridor sits flush against a wall-to-wall span of room cells.
//
// `corridor_has` is a GCC nested function: kept local because the corridor
// buffer is sized per-loop and the closure is only meaningful inside that scope.

#include <stdbool.h>
#include <stdlib.h>

#include "structural.h"
#include "../../lib/geometry.h"
#include "../../lib/grid.h"

bool dungeon_expand_rooms_along_straight_corridors(Dungeon *d) {
    Grid2D *grid = &d->grid;
    if (!grid || !grid->cells) return false;
    int w = grid->width;
    int h = grid->height;

    bool changed = false;
    int max = w * h;
    unsigned char *visited = (unsigned char *)calloc((size_t)max, 1);
    if (!visited) return false;

    const int dirs[2][2] = { {1,0}, {0,1} }; // horizontal, vertical

    CellPos *corr = (CellPos *)malloc((size_t)max * sizeof(CellPos));
    if (!corr) { free(visited); return false; }

    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            if (grid_get(grid, x, y) != CELL_ROOM) continue;
            for (int di = 0; di < 2; ++di) {
                int dx = dirs[di][0];
                int dy = dirs[di][1];
                int sx = x + dx;
                int sy = y + dy;
                int px = x - dx;
                int py = y - dy;

                if (!grid_in_bounds(grid, sx, sy)) continue;
                if (grid_get(grid, sx, sy) != CELL_HALL) continue;
                if (grid_in_bounds(grid, px, py) &&
                    grid_get(grid, px, py) == CELL_HALL) {
                    continue;
                }

                int startIdx = sy * w + sx;
                if (visited[startIdx]) continue;

                int corridorLen = 0;
                int cx = sx;
                int cy = sy;
                bool valid = true;
                bool reachedRoom = false;

                while (1) {
                    if (!grid_in_bounds(grid, cx, cy)) {
                        valid = false;
                        break;
                    }
                    CellType c = grid_get(grid, cx, cy);
                    if (c != CELL_HALL) {
                        if (c == CELL_ROOM) {
                            reachedRoom = true;
                        } else {
                            valid = false;
                        }
                        break;
                    }

                    if (corridorLen < max) {
                        corr[corridorLen].x = cx;
                        corr[corridorLen].y = cy;
                        corridorLen++;
                    }
                    visited[cy * w + cx] = 1;

                    // Abort if the corridor branches sideways — we only widen
                    // truly straight 1-wide corridors.
                    if (dx != 0) {
                        bool upHall = grid_in_bounds(grid, cx, cy - 1) &&
                                      grid_get(grid, cx, cy - 1) == CELL_HALL;
                        bool downHall = grid_in_bounds(grid, cx, cy + 1) &&
                                        grid_get(grid, cx, cy + 1) == CELL_HALL;
                        if (upHall || downHall) {
                            valid = false;
                            break;
                        }
                    } else if (dy != 0) {
                        bool leftHall = grid_in_bounds(grid, cx - 1, cy) &&
                                        grid_get(grid, cx - 1, cy) == CELL_HALL;
                        bool rightHall = grid_in_bounds(grid, cx + 1, cy) &&
                                         grid_get(grid, cx + 1, cy) == CELL_HALL;
                        if (leftHall || rightHall) {
                            valid = false;
                            break;
                        }
                    }

                    cx += dx;
                    cy += dy;
                }

                if (!valid || !reachedRoom || corridorLen < 1) continue;

                int corridor_has(int qx, int qy) {
                    for (int i = 0; i < corridorLen; ++i) {
                        if (corr[i].x == qx && corr[i].y == qy) return 1;
                    }
                    return 0;
                }

                CellPos first = corr[0];
                CellPos last = corr[corridorLen - 1];
                int corridorLenLocal = corridorLen;

                if (dx != 0) {
                    // Horizontal corridor: attempt to grow the room on each
                    // end by one column, clipped to the wall run's height.
                    int fx = first.x;
                    int fy = first.y;
                    int leftCol = fx - dx;

                    int top = fy;
                    while (top - 1 >= 0 &&
                           grid_get(grid, leftCol, top - 1) == CELL_ROOM) {
                        top--;
                    }
                    int bottom = fy;
                    while (bottom + 1 < h &&
                           grid_get(grid, leftCol, bottom + 1) == CELL_ROOM) {
                        bottom++;
                    }

                    int newCol = leftCol + dx;
                    bool canExtendLeft = true;
                    for (int yy = top; yy <= bottom && canExtendLeft; ++yy) {
                        CellType cell = grid_get(grid, newCol, yy);
                        if (cell != CELL_HALL && cell != CELL_NONE) {
                            canExtendLeft = false;
                            break;
                        }
                        for (int ox = -1; ox <= 1 && canExtendLeft; ++ox) {
                            for (int oy = -1; oy <= 1; ++oy) {
                                if (ox == 0 && oy == 0) continue;
                                int qx = newCol + ox;
                                int qy = yy + oy;
                                if (!grid_in_bounds(grid, qx, qy)) continue;
                                CellType ncell = grid_get(grid, qx, qy);
                                if (ncell == CELL_ROOM) {
                                    if (!(qx == leftCol && qy >= top && qy <= bottom)) {
                                        canExtendLeft = false;
                                        break;
                                    }
                                    } else if (ncell == CELL_HALL) {
                                    if (!corridor_has(qx, qy)) {
                                        canExtendLeft = false;
                                        break;
                                    }
                                }
                            }
                        }
                    }

                    int expansionsUsed = 0;
                    if (canExtendLeft && corridorLenLocal - expansionsUsed > 1) {
                        for (int yy = top; yy <= bottom; ++yy) {
                            grid_set(grid, newCol, yy, CELL_ROOM);
                        }
                        expansionsUsed++;
                        changed = true;
                    }

                    int lx = last.x;
                    int ly = last.y;
                    int rightCol = lx + dx;
                    top = ly;
                    while (top - 1 >= 0 &&
                           grid_get(grid, rightCol, top - 1) == CELL_ROOM) {
                        top--;
                    }
                    bottom = ly;
                    while (bottom + 1 < h &&
                           grid_get(grid, rightCol, bottom + 1) == CELL_ROOM) {
                        bottom++;
                    }

                    int newCol2 = rightCol - dx;
                    bool canExtendRight = true;
                    for (int yy = top; yy <= bottom && canExtendRight; ++yy) {
                        CellType cell = grid_get(grid, newCol2, yy);
                        if (cell != CELL_HALL && cell != CELL_NONE) {
                            canExtendRight = false;
                            break;
                        }
                        for (int ox = -1; ox <= 1 && canExtendRight; ++ox) {
                            for (int oy = -1; oy <= 1; ++oy) {
                                if (ox == 0 && oy == 0) continue;
                                int qx = newCol2 + ox;
                                int qy = yy + oy;
                                if (!grid_in_bounds(grid, qx, qy)) continue;
                                CellType ncell = grid_get(grid, qx, qy);
                                if (ncell == CELL_ROOM) {
                                    if (!(qx == rightCol && qy >= top && qy <= bottom)) {
                                        canExtendRight = false;
                                        break;
                                    }
                                    } else if (ncell == CELL_HALL) {
                                    if (!corridor_has(qx, qy)) {
                                        canExtendRight = false;
                                        break;
                                    }
                                }
                            }
                        }
                    }
                    if (canExtendRight && corridorLenLocal - expansionsUsed > 1) {
                        for (int yy = top; yy <= bottom; ++yy) {
                            grid_set(grid, newCol2, yy, CELL_ROOM);
                        }
                        changed = true;
                    }
                } else if (dy != 0) {
                    // Vertical corridor: same logic but grow along the y axis.
                    int fx = first.x;
                    int fy = first.y;
                    int topRow = fy - dy;

                    int left = fx;
                    while (left - 1 >= 0 &&
                           grid_get(grid, left - 1, topRow) == CELL_ROOM) {
                        left--;
                    }
                    int right = fx;
                    while (right + 1 < w &&
                           grid_get(grid, right + 1, topRow) == CELL_ROOM) {
                        right++;
                    }

                    int newRow = topRow + dy;
                    bool canExtendTop = true;
                    for (int xx = left; xx <= right && canExtendTop; ++xx) {
                        CellType cell = grid_get(grid, xx, newRow);
                        if (cell != CELL_HALL && cell != CELL_NONE) {
                            canExtendTop = false;
                            break;
                        }
                        for (int ox = -1; ox <= 1 && canExtendTop; ++ox) {
                            for (int oy = -1; oy <= 1; ++oy) {
                                if (ox == 0 && oy == 0) continue;
                                int qx = xx + ox;
                                int qy = newRow + oy;
                                if (!grid_in_bounds(grid, qx, qy)) continue;
                                CellType ncell = grid_get(grid, qx, qy);
                                if (ncell == CELL_ROOM) {
                                    if (!(qy == topRow && qx >= left && qx <= right)) {
                                        canExtendTop = false;
                                        break;
                                    }
                                    } else if (ncell == CELL_HALL) {
                                    if (!corridor_has(qx, qy)) {
                                        canExtendTop = false;
                                        break;
                                    }
                                }
                            }
                        }
                    }
                    int expansionsUsed = 0;
                    if (canExtendTop && corridorLenLocal - expansionsUsed > 1) {
                        for (int xx = left; xx <= right; ++xx) {
                            grid_set(grid, xx, newRow, CELL_ROOM);
                        }
                        expansionsUsed++;
                        changed = true;
                    }

                    int lx = last.x;
                    int ly = last.y;
                    int bottomRow = ly + dy;
                    left = lx;
                    while (left - 1 >= 0 &&
                           grid_get(grid, left - 1, bottomRow) == CELL_ROOM) {
                        left--;
                    }
                    right = lx;
                    while (right + 1 < w &&
                           grid_get(grid, right + 1, bottomRow) == CELL_ROOM) {
                        right++;
                    }

                    int newRow2 = bottomRow - dy;
                    bool canExtendBottom = true;
                    for (int xx = left; xx <= right && canExtendBottom; ++xx) {
                        CellType cell = grid_get(grid, xx, newRow2);
                        if (cell != CELL_HALL && cell != CELL_NONE) {
                            canExtendBottom = false;
                            break;
                        }
                        for (int ox = -1; ox <= 1 && canExtendBottom; ++ox) {
                            for (int oy = -1; oy <= 1; ++oy) {
                                if (ox == 0 && oy == 0) continue;
                                int qx = xx + ox;
                                int qy = newRow2 + oy;
                                if (!grid_in_bounds(grid, qx, qy)) continue;
                                CellType ncell = grid_get(grid, qx, qy);
                                if (ncell == CELL_ROOM) {
                                    if (!(qy == bottomRow && qx >= left && qx <= right)) {
                                        canExtendBottom = false;
                                        break;
                                    }
                                } else if (ncell == CELL_HALL) {
                                    if (!corridor_has(qx, qy)) {
                                        canExtendBottom = false;
                                        break;
                                    }
                                }
                            }
                        }
                    }
                    if (canExtendBottom && corridorLenLocal - expansionsUsed > 1) {
                        for (int xx = left; xx <= right; ++xx) {
                            grid_set(grid, xx, newRow2, CELL_ROOM);
                        }
                        changed = true;
                    }
                }
            }
        }
    }

    free(visited);
    free(corr);
    return changed;
}
