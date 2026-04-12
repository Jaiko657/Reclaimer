// Runs after entity placement; mutates only the walls layer (struts replace
// plain-wall tiles on the wall row and overlay a body tile one cell into the
// room).
//
// Call once per dungeon, after place_entities (and extraction portal) have
// run. No-op when cfg->place_struts is false.
#ifndef PHASES_07_STRUTS_H
#define PHASES_07_STRUTS_H

#include "../../areas.h"
#include "../../dungeon.h"
#include "../../entities.h"

#ifdef __cplusplus
extern "C" {
#endif

void place_struts(Dungeon *dungeon, const Areas *areas, const Placement *placement);

#ifdef __cplusplus
}
#endif

#endif // PHASES_07_STRUTS_H
