#include "game/ecs/ecs_game.h"

#include "engine/app/engine_scheduler/engine_scheduler.h"
#include "engine/ecs/ecs_proximity.h"
#include "game/services/level/game_level_manager.h"

static void sys_level_portal_tick(void)
{
    ecs_prox_iter_t it = ecs_prox_stay_begin();
    ecs_prox_view_t v;
    while (ecs_prox_stay_next(&it, &v)) {
        int portal_idx = ent_index_checked(v.trigger_owner);
        int matched_idx = ent_index_checked(v.matched_entity);
        if (portal_idx < 0 || matched_idx < 0) continue;
        if ((ecs_mask[portal_idx] & CMP_MASK(CMP_LEVEL_PORTAL)) == 0) continue;
        if (!ecs_role_is_player_idx(matched_idx)) continue;

        switch (cmp_level_portal[portal_idx].kind) {
            case LEVEL_PORTAL_NEXT:
                if (game_level_manager_current_scene() == LEVEL_SCENE_HUB) {
                    game_level_manager_request_go_to_next_level();
                    return;
                }
                break;

            case LEVEL_PORTAL_RETURN_HUB:
                if (game_level_manager_current_scene() == LEVEL_SCENE_MAP) {
                    game_level_manager_request_return_to_hub();
                    return;
                }
                break;
        }
    }
}

SYSTEMS_ADAPT_VOID(sys_level_portal_tick_adapt, sys_level_portal_tick)
