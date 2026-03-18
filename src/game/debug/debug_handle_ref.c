#include "game/debug/debug_handle_ref.h"

#include "engine/ecs/core/ecs_core.h"
#include "engine/ecs/ecs_engine.h"

#include <stdio.h>

void debug_handle_ref_format(ecs_entity_t handle, char* out, size_t out_cap)
{
    if (!out || out_cap == 0) return;

    const char* derived_name = "<none>";
    int idx = ent_index_checked(handle);
    if (idx >= 0 && ecs_alive_idx(idx) &&
        (ecs_mask[idx] & CMP_MASK(CMP_NAME)) != 0 &&
        cmp_name[idx].name[0] != '\0') {
        derived_name = cmp_name[idx].name;
    } else if (idx < 0 || !ecs_alive_handle(handle)) {
        derived_name = "<dead-or-invalid>";
    }

    snprintf(out, out_cap,
             "entity=%u gen=%u (derived name=%s)",
             handle.idx, handle.gen, derived_name);
    out[out_cap - 1] = '\0';
}
