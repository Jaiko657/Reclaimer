// Phase 01 / grid — step 0 (buffer init) + helper for appending rooms.

#include <stdlib.h>

#include "internal.h"

bool dungeon_step0_init(Dungeon *d, const DungeonConfig *cfg, uint32_t *rng_state) {
    (void)rng_state;
    // Grid is dimensioned (width + 2) x (height + 2) so pathfinding always has
    // a 1-tile wall margin without needing special bounds checks.
    int w = cfg->width + 2;
    int h = cfg->height + 2;
    if (!dungeon_init_grid(d, w, h)) return false;
    d->room_count = 0;
    d->room_capacity = 0;
    d->rooms = NULL;
    d->points = NULL;
    d->point_count = 0;
    d->triangles = NULL;
    d->triangle_count = 0;
    d->edges = NULL;
    d->edge_count = 0;
    d->mst_edges = NULL;
    d->mst_edge_count = 0;
    d->selected_edges = NULL;
    d->selected_edge_count = 0;
    d->paths = NULL;
    d->path_count = 0;
    d->has_bad_corner_rooms = false;
    return true;
}

bool dungeon_add_room(Dungeon *d, const Room *room) {
    if (d->room_count == d->room_capacity) {
        int new_cap = d->room_capacity ? d->room_capacity * 2 : 16;
        Room *r = (Room *)realloc(d->rooms, (size_t)new_cap * sizeof(Room));
        if (!r) return false;
        d->rooms = r;
        d->room_capacity = new_cap;
    }
    d->rooms[d->room_count++] = *room;
    return true;
}
