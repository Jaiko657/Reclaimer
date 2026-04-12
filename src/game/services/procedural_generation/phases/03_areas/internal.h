// Internal helpers shared between the phase-03 (areas) translation units.
// Component (flood-fill result) + rectangle extractor are both used by the
// orchestrator in areas.c.
#ifndef PHASE_03_AREAS_INTERNAL_H
#define PHASE_03_AREAS_INTERNAL_H

#include <stdbool.h>

#include "../../areas.h"

#define MAX_ROOMS 256

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    int x, y;
} Tile;

typedef struct {
    Tile *tiles;
    int count;
    int capacity;
    int minX, maxX, minY, maxY;
} Component;

void comp_add_tile(Component *c, int x, int y);

// Largest-rectangle decomposition of a single connected room component.
// Returns a newly-allocated RoomAreaRect array; caller must free().
RoomAreaRect *compute_rects_for_component(const Component *c,
                                          int room_id,
                                          int *out_count);

#ifdef __cplusplus
}
#endif

#endif // PHASE_03_AREAS_INTERNAL_H
