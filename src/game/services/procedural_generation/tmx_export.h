#ifndef TMX_EXPORT_H
#define TMX_EXPORT_H

#include "dungeon.h"
#include "areas.h"
#include "entities.h"
#include "phases/08_decorations/decorations.h"

// Serialize dungeon (with precomputed tiled layers and areas) to a TMX string.
// Uses the same config as the Tiled/Entities phase: log_comment and cfg control
// what is included (e.g. cfg->add_doors for the entities layer). If cfg is NULL,
// entity/decoration steps are skipped. If `placement` is non-NULL, its mech
// trim/containers layers and placed entities are emitted too (
// dungeon._placement wiring).
// Returns heap-allocated null-terminated string which the caller must free,
// or NULL on failure.
char *dungeon_to_tmx(const Dungeon *d, const Areas *areas, const char *log_comment,
                     const DungeonConfig *cfg, const Placement *placement,
                     const Decorations *decorations);

#endif // TMX_EXPORT_H

