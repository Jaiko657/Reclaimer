// Phase 02 / structural — public interface for the post-generation grid
//
// Each function mutates the dungeon grid in-place. None of them recompute the
// bad-corner flag; that's the caller's responsibility if validation is run
// again afterward.
#ifndef PHASE_02_STRUCTURAL_H
#define PHASE_02_STRUCTURAL_H

#include <stdbool.h>

#include "../../dungeon.h"

#ifdef __cplusplus
extern "C" {
#endif

// Returns true if at least one room was grown (for iterative application).
bool dungeon_expand_rooms_along_straight_corridors(Dungeon *d);

void dungeon_join_rooms(Dungeon *d);
void dungeon_widen_doors(Dungeon *d);
void dungeon_fix_two_tall_vertical_gaps(Dungeon *d);
void dungeon_remove_one_tile_teeth(Dungeon *d);

#ifdef __cplusplus
}
#endif

#endif // PHASE_02_STRUCTURAL_H
