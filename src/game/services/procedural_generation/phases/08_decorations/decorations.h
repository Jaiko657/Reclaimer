// Phase 08 — room decorations applied after entity placement.
// Produces per-layer object lists (computers / teaching / boxes / bins) plus
// a tile layer (screens). All five are consumed by the TMX exporter.
//
// The Decorations struct owns every allocation it contains; call
// decorations_free() to release.
#ifndef PHASES_08_DECORATIONS_H
#define PHASES_08_DECORATIONS_H

#include <stdint.h>
#include <stdbool.h>

#include "../../areas.h"
#include "../../dungeon.h"
#include "../../entities.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint32_t gid;
    // Pixels. All decoration objects are 32x32 so width/height are implicit.
    int x, y;
} DecoObject;

typedef struct {
    DecoObject *data;
    int count;
    int capacity;
} DecoObjectList;

typedef struct {
    DecoObjectList computers;
    DecoObjectList teaching;
    DecoObjectList boxes;
    DecoObjectList bins;

    // Tile layer for screens; length = w*h when populated, NULL when no
    // screen was placed. Entry 0 means "no screen".
    int32_t *screens;
    int screens_w;
    int screens_h;
} Decorations;

// Runs all eight passes (large teaching, large computers, standard teaching,
// standard computers, boxes, screens, side computers, bins) in the same order
void place_decorations(const Dungeon *dungeon,
                       const Areas *areas,
                       const Placement *placement,
                       uint32_t seed,
                       Decorations *out);

void decorations_free(Decorations *d);

#ifdef __cplusplus
}
#endif

#endif // PHASES_08_DECORATIONS_H
