//
// Scatters small "junk" prop entities (pipe segments, cable bundles, ...) near
// the inside edges of normal rooms. Items are 16×16 entities appended to the
// placement entity list so the existing TMX writer emits them in the
// `entities` objectgroup alongside game entities.
//
// Rules (
//   * Inside the rect-union of a room (rects-as-room semantics)
//   * "Near the edge": at least one cardinal neighbour is wall/OOB/non-room
//   * Skip start room (areaType == "start") and acid-danger rooms
//   * Never on a tile already covered by a placed entity, decoration object,
//     screen tile, door, or 1-tile clearance ring around any door
//   * Per-room item count = round(eligible_edge_tiles * ITEM_RATE)
#ifndef PHASES_09_ITEMS_H
#define PHASES_09_ITEMS_H

#include <stdint.h>

#include "../../areas.h"
#include "../../dungeon.h"
#include "../../entities.h"
#include "../08_decorations/decorations.h"

#ifdef __cplusplus
extern "C" {
#endif

// Append item entities into `placement->entities`. `decorations` is optional
// (NULL is treated as "no decorations placed").
//
// Returns the number of items appended.
int place_items(const Dungeon *dungeon,
                const Areas *areas,
                Placement *placement,
                const Decorations *decorations,
                uint32_t seed);

#ifdef __cplusplus
}
#endif

#endif // PHASES_09_ITEMS_H
