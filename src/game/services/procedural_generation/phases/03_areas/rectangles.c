// Phase 03 / rectangles — decompose a connected room component into a
// minimal-ish set of axis-aligned rectangles

#include <stdlib.h>

#include "internal.h"

RoomAreaRect *compute_rects_for_component(const Component *c, int room_id, int *out_count) {
    *out_count = 0;
    if (c->count == 0) return NULL;
    int minX = c->minX, maxX = c->maxX;
    int minY = c->minY, maxY = c->maxY;

    // Local coordinate frame (0..w-1, 0..h-1) aligned to the component's
    // bounding box. `mask` is a dense 1 bit per cell of that frame.
    int w = maxX - minX + 1;
    int h = maxY - minY + 1;
    int *mask = (int *)calloc((size_t)w * (size_t)h, sizeof(int));
    if (!mask) return NULL;
    for (int i = 0; i < c->count; ++i) {
        int x = c->tiles[i].x - minX;
        int y = c->tiles[i].y - minY;
        mask[y * w + x] = 1;
    }

    // For each column, build the list of vertical runs (segments). We'll
    // then merge identical (y, h) segments across adjacent columns to form
    // rectangles.
    typedef struct { int y, h, used; } Seg;
    Seg **columns = (Seg **)calloc((size_t)w, sizeof(Seg *));
    int *colCounts = (int *)calloc((size_t)w, sizeof(int));
    int *colCaps = (int *)calloc((size_t)w, sizeof(int));

    for (int x = 0; x < w; ++x) {
        int y = 0;
        while (y < h) {
            if (mask[y * w + x]) {
                int y0 = y;
                while (y + 1 < h && mask[(y + 1) * w + x]) y++;
                int seg_h = y - y0 + 1;
                int idx = colCounts[x]++;
                if (idx == colCaps[x]) {
                    int new_cap = colCaps[x] ? colCaps[x] * 2 : 4;
                    Seg *ns = (Seg *)realloc(columns[x], (size_t)new_cap * sizeof(Seg));
                    if (!ns) { /* OOM tolerated: we may under-report */ }
                    columns[x] = ns;
                    colCaps[x] = new_cap;
                }
                columns[x][idx].y = y0;
                columns[x][idx].h = seg_h;
                columns[x][idx].used = 0;
            }
            y++;
        }
    }

    int rectCap = 16;
    int rectCount = 0;
    RoomAreaRect *rects = (RoomAreaRect *)malloc((size_t)rectCap * sizeof(RoomAreaRect));

    // Greedy left-to-right merge: for each unused segment in column x, extend
    // right as far as we can find an identical (y, h) segment that's also
    // still unused.
    for (int x = 0; x < w; ++x) {
        Seg *segs = columns[x];
        int sc = colCounts[x];
        for (int si = 0; si < sc; ++si) {
            if (segs[si].used) continue;
            int y0 = segs[si].y;
            int hh = segs[si].h;
            int width = 1;
            segs[si].used = 1;
            for (int nx = x + 1; nx < w; ++nx) {
                Seg *nsegs = columns[nx];
                int nsc = colCounts[nx];
                int found = -1;
                for (int nsi = 0; nsi < nsc; ++nsi) {
                    if (!nsegs[nsi].used && nsegs[nsi].y == y0 && nsegs[nsi].h == hh) {
                        found = nsi;
                        break;
                    }
                }
                if (found < 0) break;
                nsegs[found].used = 1;
                width++;
            }
            if (rectCount == rectCap) {
                rectCap *= 2;
                RoomAreaRect *nr = (RoomAreaRect *)realloc(rects, (size_t)rectCap * sizeof(RoomAreaRect));
                if (!nr) break;
                rects = nr;
            }
            rects[rectCount].x = minX + x;
            rects[rectCount].y = minY + y0;
            rects[rectCount].w = width;
            rects[rectCount].h = hh;
            rects[rectCount].room_id = room_id;
            rectCount++;
        }
    }

    for (int x = 0; x < w; ++x) free(columns[x]);
    free(columns);
    free(colCounts);
    free(colCaps);
    free(mask);
    *out_count = rectCount;
    return rects;
}
