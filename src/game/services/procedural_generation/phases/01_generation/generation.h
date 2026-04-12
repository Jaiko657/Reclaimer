// Phase 01 / generation — public surface.
#ifndef PHASE_01_GENERATION_H
#define PHASE_01_GENERATION_H

#include "../../dungeon.h"

#ifdef __cplusplus
extern "C" {
#endif

// Single pass generator (steps 0..5). Returns false if any step fails.
bool dungeon_generate(Dungeon *d, const DungeonConfig *cfg);

// High-level regenerate with the seed-fix retry loop.
GenerateStatus dungeon_regenerate(Dungeon *d, const DungeonConfig *base_cfg,
                                  uint32_t *out_effective_seed);

// Repair passes that attempt to eliminate corner-exit rooms by re-running
// pathfinding with escalating corner penalties.
bool dungeon_try_repair_corner_exits_by_repath(
    Dungeon *d, const DungeonConfig *cfg, int max_passes);

void dungeon_clear_carved_hallways(Dungeon *d);

// Validation + stats.
void dungeon_compute_bad_corner_rooms(Dungeon *d);
bool dungeon_has_corner_exit_rooms(const Dungeon *d);
bool dungeon_has_invalid_hallway_components(const Dungeon *d);
void dungeon_compute_bad_hallway_cells(Dungeon *d);
void dungeon_get_last_seed_fix_stats(SeedFixStats *out);

#ifdef __cplusplus
}
#endif

#endif // PHASE_01_GENERATION_H
