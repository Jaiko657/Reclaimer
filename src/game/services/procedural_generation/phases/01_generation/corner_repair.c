// Phase 01 / cornerRepair — repair pass that re-runs A* with escalating
// corner penalties instead of rerolling the seed

#include <stdbool.h>
#include <stdint.h>
#include <time.h>

#include "internal.h"

void dungeon_clear_carved_hallways(Dungeon *d) {
    if (!d || !d->grid.cells) return;
    int len = d->grid.width * d->grid.height;
    for (int i = 0; i < len; ++i) {
        if (d->grid.cells[i] == (uint8_t)CELL_HALL) {
            d->grid.cells[i] = (uint8_t)CELL_NONE;
        }
    }
}

bool dungeon_try_repair_corner_exits_by_repath(
    Dungeon *d,
    const DungeonConfig *cfg,
    int max_passes)
{
    if (!d || !cfg) return false;
    if (!d->has_bad_corner_rooms) return true;

    int base_corner = cfg->corner_penalty;
    int base_adj = cfg->adjacent_to_corner_penalty;

    for (int i = 0; i < max_passes; ++i) {
        // Scale = 2^(i+1); fall back to 8/5 if the base config uses 0 (so we
        // always escalate instead of stalling). No wall-
        // clock budget here — the enclosing seed-fix loop is deterministic,
        // and `max_passes` itself caps the work per attempt.
        int scale = 1 << (i + 1);
        DungeonConfig scaled = *cfg;
        scaled.corner_penalty = (base_corner > 0 ? base_corner : 8) * scale;
        scaled.adjacent_to_corner_penalty = (base_adj > 0 ? base_adj : 5) * scale;

        dungeon_clear_carved_hallways(d);
        if (!dungeon_step5_pathfind(d, &scaled)) return false;
        dungeon_compute_bad_corner_rooms(d);
        if (!d->has_bad_corner_rooms) return true;
    }
    return false;
}
