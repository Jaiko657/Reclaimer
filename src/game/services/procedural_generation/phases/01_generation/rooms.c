// Phase 01 / rooms — step 1: random room placement with 1-tile buffer

#include <stdlib.h>

#include "internal.h"
#include "../../lib/rng.h"

bool dungeon_step1_place_rooms(Dungeon *d, const DungeonConfig *cfg, uint32_t *rng_state) {
    // on overlap with any existing room's 1-tile buffer (via room_intersect).
    int attempts = cfg->room_count * 20;
    for (int i = 0; i < attempts && d->room_count < cfg->room_count; ++i) {
        int minW = cfg->room_min_w > 1 ? cfg->room_min_w : 1;
        int minH = cfg->room_min_h > 1 ? cfg->room_min_h : 1;
        int maxW = cfg->room_max_w > minW ? cfg->room_max_w : minW;
        int maxH = cfg->room_max_h > minH ? cfg->room_max_h : minH;

        int w = rng_next_int(rng_state, minW, maxW);
        int h = rng_next_int(rng_state, minH, maxH);
        if (w > cfg->width || h > cfg->height) continue;

        int x = rng_next_int(rng_state, 1, cfg->width - w + 1);
        int y = rng_next_int(rng_state, 1, cfg->height - h + 1);

        Room room = { x, y, w, h };
        Room buffer = { x - 1, y - 1, w + 2, h + 2 };

        if (room_x_min(&room) < 1 || room_y_min(&room) < 1 ||
            room_x_max(&room) > cfg->width + 1 || room_y_max(&room) > cfg->height + 1) {
            continue;
        }

        bool ok = true;
        for (int r = 0; r < d->room_count; ++r) {
            if (room_intersect(&d->rooms[r], &buffer)) {
                ok = false;
                break;
            }
        }
        if (!ok) continue;

        if (!dungeon_add_room(d, &room)) return false;
        for (int yy = room_y_min(&room); yy < room_y_max(&room); ++yy) {
            for (int xx = room_x_min(&room); xx < room_x_max(&room); ++xx) {
                grid_set(&d->grid, xx, yy, CELL_ROOM);
            }
        }
    }

    // Room centres double as the Delaunay input.
    d->point_count = d->room_count;
    if (d->point_count > 0) {
        d->points = (Point2D *)malloc((size_t)d->point_count * sizeof(Point2D));
        if (!d->points) return false;
        for (int i = 0; i < d->room_count; ++i) {
            d->points[i] = room_center(&d->rooms[i]);
        }
    }
    return true;
}

bool dungeon_step2_triangulate(Dungeon *d) {
    if (d->point_count < 2) return true;
    TriangleVec tris;
    EdgeVec edges;
    delaunay_triangulate(d->points, d->point_count, &tris, &edges);
    d->triangles = tris.items;
    d->triangle_count = tris.count;
    d->edges = edges.items;
    d->edge_count = edges.count;
    return true;
}
