#include "game/ecs/ecs_game.h"

#include "engine/app/engine_scheduler/engine_scheduler.h"
#include "engine/core/input/input.h"
#include "engine/ecs/core/ecs_core.h"
#include "engine/ecs/ecs_proximity.h"
#include "engine/services/effects/fx_anim_library.h"
#include "engine/services/toast/toast.h"
#include "game/game_actions.h"
#include "game/game_fx_ids.h"

#define SECURITY_SYSTEM_DISABLE_DURATION 30.0f

static bool security_system_player_in_trigger(int ss_idx)
{
    ecs_entity_t owner = handle_from_index(ss_idx);
    ecs_prox_iter_t it;
    ecs_prox_view_t v;

    it = ecs_prox_enter_begin();
    while (ecs_prox_enter_next(&it, &v)) {
        if (v.trigger_owner.idx != owner.idx || v.trigger_owner.gen != owner.gen) continue;
        int mi = ent_index_checked(v.matched_entity);
        if (ecs_role_is_player_idx(mi)) return true;
    }

    it = ecs_prox_stay_begin();
    while (ecs_prox_stay_next(&it, &v)) {
        if (v.trigger_owner.idx != owner.idx || v.trigger_owner.gen != owner.gen) continue;
        int mi = ent_index_checked(v.matched_entity);
        if (ecs_role_is_player_idx(mi)) return true;
    }

    return false;
}

/* Ticks disable timer and handles player interaction (E key to disable). */
void sys_security_system_tick(float dt, const input_t* in)
{
    const ComponentMask req = CMP_MASK(CMP_SECURITY_SYSTEM);

    for (int idx = 0; idx < ECS_MAX_ENTITIES; ++idx) {
        if (!ecs_alive_idx(idx)) continue;
        if ((ecs_mask[idx] & req) != req) continue;

        cmp_security_system_t* ss = &cmp_security_system[idx];

        if (ss->is_disabled) {
            ss->disable_timer -= dt;
            if (ss->disable_timer <= 0.0f) {
                ss->is_disabled   = false;
                ss->disable_timer = 0.0f;
                ui_toast(3.0f, "Security System Re-enabled");
            }
            continue;
        }

        if (!security_system_player_in_trigger(idx)) continue;
        if (!input_pressed(in, ACT_INTERACT)) continue;

        ss->is_disabled   = true;
        ss->disable_timer = SECURITY_SYSTEM_DISABLE_DURATION;
        if ((ecs_mask[idx] & CMP_MASK(CMP_POS)) != 0) {
            (void)fx_anim_library_spawn(GAME_FX_ALERT,
                                        (gfx_vec2){ cmp_pos[idx].x, cmp_pos[idx].y });
        }
        ui_toast(4.0f, "Security System Disabled for 30 seconds");
    }
}

/* Runs after sys_security_node_broadcast (priority 59).
   Drains the security system's inbox and forwards ALLY_REPORT events to all
   linked mechs, unless the security system is currently disabled. */
void sys_security_system_broadcast(float dt)
{
    (void)dt;

    const ComponentMask req = CMP_MASK(CMP_SECURITY_SYSTEM) | CMP_MASK(CMP_PERCEPTION_INBOX);

    for (int idx = 0; idx < ECS_MAX_ENTITIES; ++idx) {
        if (!ecs_alive_idx(idx)) continue;
        if ((ecs_mask[idx] & req) != req) continue;

        cmp_security_system_t* ss = &cmp_security_system[idx];

        perception_event_t ev;
        while (cmp_perception_inbox_pop(idx, &ev)) {
            if (ss->is_disabled) continue;

            for (int m = 0; m < ss->mech_count; ++m) {
                int midx = ent_index_checked(ss->mech_handles[m]);
                if (midx < 0 || !ecs_alive_idx(midx)) continue;
                if ((ecs_mask[midx] & CMP_MASK(CMP_PERCEPTION_INBOX)) == 0) continue;
                cmp_perception_inbox_push(midx, &ev);
            }
        }
    }
}

SYSTEMS_ADAPT_BOTH(sys_security_system_tick_adapt, sys_security_system_tick)
SYSTEMS_ADAPT_DT(sys_security_system_broadcast_adapt, sys_security_system_broadcast)
