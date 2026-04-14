#include "game/ecs/ecs_game.h"
#include "game/services/extraction/game_extraction_status.h"
#include "engine/core/input/input.h"
#include "engine/services/toast/toast.h"

void sys_objective_tracker_adapt(float dt, const input_t* in)
{
    (void)dt; (void)in;

    int total = 0;
    int fixed_count = 0;
    for (int i = 0; i < ECS_MAX_ENTITIES; ++i) {
        if ((ecs_mask[i] & CMP_MASK(CMP_REPAIRABLE_OBJECTIVE)) == 0) continue;
        ++total;
        if (cmp_repairable_objective[i].fixed) ++fixed_count;
    }

    for (int i = 0; i < ECS_MAX_ENTITIES; ++i) {
        if ((ecs_mask[i] & CMP_MASK(CMP_OBJECTIVE_TRACKER)) == 0) continue;
        cmp_objective_tracker_t* t = &cmp_objective_tracker[i];

        if (fixed_count > t->last_fixed_count) {
            ui_toast(2.0f, "%d/%d objectives fixed", fixed_count, total);
            t->last_fixed_count = fixed_count;
        }

        if (total > 0 && fixed_count == total &&
            game_extraction_status_get() != EXTRACTION_READY) {
            game_extraction_status_set(EXTRACTION_READY);
        }
    }
}
