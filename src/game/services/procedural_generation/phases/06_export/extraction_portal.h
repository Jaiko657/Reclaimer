#ifndef PHASE_06_EXPORT_EXTRACTION_PORTAL_H
#define PHASE_06_EXPORT_EXTRACTION_PORTAL_H

#include <stdbool.h>

#include "../../areas.h"
#include "../../dungeon.h"
#include "../../entities.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    int portal_col;
    int portal_row;
    bool expanded;
} ExtractionPortalResult;

bool add_extraction_portal(Dungeon *d, Areas *areas, Placement *placement,
                           ExtractionPortalResult *out);

#ifdef __cplusplus
}
#endif

#endif // PHASE_06_EXPORT_EXTRACTION_PORTAL_H
