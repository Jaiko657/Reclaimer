// Phase 03 / areas — orchestrator. Runs the flood-fill over CELL_ROOM cells,
// hands each connected component to the rectangle extractor, detects door
// tiles and groups them into door-area rects, then asks metadata.c to
// compute per-room distance/importance/area type.
//
// The concrete building blocks live next door:
//   phases/03_areas/flood.c        — Component growth (`comp_add_tile`)
//   phases/03_areas/rectangles.c   — `compute_rects_for_component`
//   phases/03_areas/metadata.c     — `compute_room_metadata` + colour/area helpers

#include "areas.h"
#include "tiling.h"
#include "phases/03_areas/internal.h"

#include <stdlib.h>
#include <string.h>
#include <stdbool.h>

Areas compute_areas_for_dungeon(const Dungeon *d) {
    Areas res;
    memset(&res, 0, sizeof(res));
    if (!d || !d->grid.cells) return res;

    const Grid2D *g = &d->grid;
    int w = g->width;
    int h = g->height;
    int len = w * h;

    bool *visited = (bool *)calloc((size_t)len, sizeof(bool));
    if (!visited) return res;

    Component *components = NULL;
    int compCount = 0;
    int compCap = 0;

    // --- Flood-fill each CELL_ROOM connected component ---
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            if (grid_get(g, x, y) != CELL_ROOM) continue;
            int idx0 = y * w + x;
            if (visited[idx0]) continue;
            if (compCount == compCap) {
                int new_cap = compCap ? compCap * 2 : 8;
                Component *nc = (Component *)realloc(components, (size_t)new_cap * sizeof(Component));
                if (!nc) goto done;
                components = nc;
                compCap = new_cap;
            }
            Component *c = &components[compCount];
            memset(c, 0, sizeof(*c));

            int qcap = 32, qlen = 0;
            int *qx = (int *)malloc((size_t)qcap * sizeof(int));
            int *qy = (int *)malloc((size_t)qcap * sizeof(int));
            if (!qx || !qy) { free(qx); free(qy); goto done; }
            qx[qlen] = x;
            qy[qlen] = y;
            qlen++;
            visited[idx0] = true;

            while (qlen > 0) {
                int cx = qx[--qlen];
                int cy = qy[qlen];
                comp_add_tile(c, cx, cy);
                static const int dirs[4][2] = { {1,0}, {-1,0}, {0,1}, {0,-1} };
                for (int di = 0; di < 4; ++di) {
                    int nx = cx + dirs[di][0];
                    int ny = cy + dirs[di][1];
                    if (!grid_in_bounds(g, nx, ny)) continue;
                    if (grid_get(g, nx, ny) != CELL_ROOM) continue;
                    int nidx = ny * w + nx;
                    if (visited[nidx]) continue;
                    visited[nidx] = true;
                    if (qlen == qcap) {
                        qcap *= 2;
                        int *nqx = (int *)realloc(qx, (size_t)qcap * sizeof(int));
                        if (!nqx) { free(qy); goto done; }
                        qx = nqx;
                        int *nqy = (int *)realloc(qy, (size_t)qcap * sizeof(int));
                        if (!nqy) { free(qx); goto done; }
                        qy = nqy;
                    }
                    qx[qlen] = nx;
                    qy[qlen] = ny;
                    qlen++;
                }
            }
            free(qx); free(qy);
            compCount++;
        }
    }

    typedef struct { int idx; double cx, cy; } CompInfo;
    CompInfo *info = NULL;
    if (compCount > 0) {
        info = (CompInfo *)malloc((size_t)compCount * sizeof(CompInfo));
    }
    for (int i = 0; i < compCount; ++i) {
        Component *c = &components[i];
        double cx = (c->minX + c->maxX) * 0.5;
        double cy = (c->minY + c->maxY) * 0.5;
        info[i].idx = i;
        info[i].cx = cx;
        info[i].cy = cy;
    }
    for (int i = 0; i < compCount; ++i) {
        for (int j = i + 1; j < compCount; ++j) {
            if (info[i].cy < info[j].cy ||
                (info[i].cy == info[j].cy && info[i].cx < info[j].cx)) {
                CompInfo tmp = info[i];
                info[i] = info[j];
                info[j] = tmp;
            }
        }
    }

    // --- Build room rects and tile->room_id map ---
    int roomRectCap = 32, roomRectCount = 0;
    RoomAreaRect *roomRects = (RoomAreaRect *)malloc((size_t)roomRectCap * sizeof(RoomAreaRect));
    int *tileRoomId = NULL;
    if (len > 0) {
        tileRoomId = (int *)malloc((size_t)len * sizeof(int));
        if (!tileRoomId) goto done;
        for (int i = 0; i < len; ++i) tileRoomId[i] = -1;
    }

    for (int rid = 0; rid < compCount; ++rid) {
        Component *c = &components[info[rid].idx];
        for (int ti = 0; ti < c->count; ++ti) {
            int idx = c->tiles[ti].y * w + c->tiles[ti].x;
            tileRoomId[idx] = rid;
        }
        int count = 0;
        RoomAreaRect *rects = compute_rects_for_component(c, rid, &count);
        if (!rects || count == 0) {
            free(rects);
            continue;
        }
        if (roomRectCount + count > roomRectCap) {
            roomRectCap = (roomRectCount + count) * 2;
            RoomAreaRect *nr = (RoomAreaRect *)realloc(roomRects, (size_t)roomRectCap * sizeof(RoomAreaRect));
            if (!nr) { free(rects); goto done; }
            roomRects = nr;
        }
        for (int j = 0; j < count; ++j) {
            roomRects[roomRectCount++] = rects[j];
        }
        free(rects);
    }

    // --- Doors: find hallway tiles between rooms, group 1- and 2-wide doors ---
    int doorCap = 16, doorCount = 0;
    DoorAreaRect *doorRects = (DoorAreaRect *)malloc((size_t)doorCap * sizeof(DoorAreaRect));
    if (!doorRects) goto done;

    typedef struct {
        int x, y;
        int type; // 1=single, 2=doubleLeft, 3=doubleRight
    } DoorTile2;

    DoorTile2 *doorsRaw = NULL;
    int doorsRawCount = 0, doorsRawCap = 0;
    unsigned char *visitedRows = (unsigned char *)calloc((size_t)len, 1);
    if (!visitedRows) goto done;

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
            if (visitedRows[rowIndex]) continue;
            visitedRows[rowIndex] = 1;

            if (doorsRawCount + (width == 1 ? 1 : 2) > doorsRawCap) {
                int newCap = doorsRawCap ? doorsRawCap * 2 : 16;
                if (newCap < doorsRawCount + 2) newCap = doorsRawCount + 2;
                DoorTile2 *nd = (DoorTile2 *)realloc(doorsRaw, (size_t)newCap * sizeof(DoorTile2));
                if (!nd) { free(doorsRaw); goto done; }
                doorsRaw = nd;
                doorsRawCap = newCap;
            }
            if (width == 1) {
                doorsRaw[doorsRawCount].x = wl;
                doorsRaw[doorsRawCount].y = y;
                doorsRaw[doorsRawCount].type = 1;
                doorsRawCount++;
            } else {
                doorsRaw[doorsRawCount].x = wl;
                doorsRaw[doorsRawCount].y = y;
                doorsRaw[doorsRawCount].type = 2;
                doorsRawCount++;
                doorsRaw[doorsRawCount].x = wr;
                doorsRaw[doorsRawCount].y = y;
                doorsRaw[doorsRawCount].type = 3;
                doorsRawCount++;
            }
        }
    }

    for (int i = 0; i < doorsRawCount; ++i) {
        for (int j = i + 1; j < doorsRawCount; ++j) {
            if (doorsRaw[j].y < doorsRaw[i].y ||
                (doorsRaw[j].y == doorsRaw[i].y && doorsRaw[j].x < doorsRaw[i].x)) {
                DoorTile2 tmp = doorsRaw[i];
                doorsRaw[i] = doorsRaw[j];
                doorsRaw[j] = tmp;
            }
        }
    }

    int idxDoor = 0;
    while (idxDoor < doorsRawCount) {
        DoorTile2 dt = doorsRaw[idxDoor];
        int groupCount = 1;
        int tilesX[2] = { dt.x, dt.x };
        int tilesY[2] = { dt.y, dt.y };

        if (dt.type == 2 && idxDoor + 1 < doorsRawCount) {
            DoorTile2 next = doorsRaw[idxDoor + 1];
            if (next.type == 3 && next.y == dt.y && next.x == dt.x + 1) {
                groupCount = 2;
                tilesX[0] = dt.x;
                tilesY[0] = dt.y;
                tilesX[1] = next.x;
                tilesY[1] = next.y;
                idxDoor += 2;
            } else {
                idxDoor += 1;
            }
        } else {
            idxDoor += 1;
        }

        int minX = tilesX[0], maxX = tilesX[0];
        int minY = tilesY[0], maxY = tilesY[0];
        for (int k = 1; k < groupCount; ++k) {
            if (tilesX[k] < minX) minX = tilesX[k];
            if (tilesX[k] > maxX) maxX = tilesX[k];
            if (tilesY[k] < minY) minY = tilesY[k];
            if (tilesY[k] > maxY) maxY = tilesY[k];
        }

        int roomA = -1, roomB = -1;
        static const int dirs4[4][2] = { {1,0}, {-1,0}, {0,1}, {0,-1} };
        for (int k = 0; k < groupCount; ++k) {
            int tx = tilesX[k];
            int ty = tilesY[k];
            for (int di = 0; di < 4; ++di) {
                int nx = tx + dirs4[di][0];
                int ny = ty + dirs4[di][1];
                if (!grid_in_bounds(g, nx, ny)) continue;
                if (grid_get(g, nx, ny) != CELL_ROOM) continue;
                int rid = tileRoomId ? tileRoomId[ny * w + nx] : -1;
                if (rid < 0) continue;
                if (roomA < 0) roomA = rid;
                else if (rid != roomA && roomB < 0) roomB = rid;
            }
        }
        if (roomA < 0) continue;
        if (roomB < 0) roomB = roomA;

        if (doorCount == doorCap) {
            doorCap *= 2;
            DoorAreaRect *nd = (DoorAreaRect *)realloc(doorRects, (size_t)doorCap * sizeof(DoorAreaRect));
            if (!nd) goto done;
            doorRects = nd;
        }
        doorRects[doorCount].x = minX;
        doorRects[doorCount].y = minY;
        doorRects[doorCount].w = maxX - minX + 1;
        doorRects[doorCount].h = maxY - minY + 1;
        doorRects[doorCount].room_a = roomA;
        doorRects[doorCount].room_b = roomB;
        doorCount++;
    }

    free(doorsRaw);
    free(visitedRows);

    res.rooms = roomRects;
    res.room_count = roomRectCount;
    res.doors = doorRects;
    res.door_count = doorCount;

    compute_room_metadata(&res);

done:
    if (components) {
        for (int i = 0; i < compCount; ++i) {
            free(components[i].tiles);
        }
    }
    free(components);
    free(visited);
    free(info);
    free(tileRoomId);
    return res;
}
