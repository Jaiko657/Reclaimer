// Phase 03 / flood — dynamic array helper for room-component tiles found by
// Component class (add-tile behaviour).

#include <stdlib.h>

#include "internal.h"

void comp_add_tile(Component *c, int x, int y) {
    if (c->count == c->capacity) {
        int new_cap = c->capacity ? c->capacity * 2 : 32;
        Tile *t = (Tile *)realloc(c->tiles, (size_t)new_cap * sizeof(Tile));
        if (!t) return;
        c->tiles = t;
        c->capacity = new_cap;
    }
    c->tiles[c->count].x = x;
    c->tiles[c->count].y = y;
    c->count++;
    // Maintain the axis-aligned bounding box as tiles are added so the
    // rectangle extractor doesn't have to re-scan later.
    if (c->count == 1) {
        c->minX = c->maxX = x;
        c->minY = c->maxY = y;
    } else {
        if (x < c->minX) c->minX = x;
        if (x > c->maxX) c->maxX = x;
        if (y < c->minY) c->minY = y;
        if (y > c->maxY) c->maxY = y;
    }
}
