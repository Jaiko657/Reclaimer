#include "game/ecs/ecs_game.h"
#include "engine/app/engine_scheduler/engine_scheduler.h"
#include <string.h>
#include <stdio.h>

static const char* const k_dir_suffix[8] = {
    "n", "ne", "e", "se", "s", "sw", "w", "nw"
};

static const char* player_anim_prefix_for_holding(player_holding_t holding)
{
    switch (holding) {
        case PLAYER_HOLDING_GRAV_GUN: return "grav_gun_";
        case PLAYER_HOLDING_NOTHING:
        default: return "";
    }
}

static bool drone_is_alert_task(ai_task_type_t task)
{
    switch (task) {
        case AI_TASK_DRONE_SPOT:
        case AI_TASK_DRONE_RADIO:
        case AI_TASK_DRONE_WAIT:
            return true;
        default:
            return false;
    }
}

static void sys_anim_controller_impl(void)
{
    for (int idx = 0; idx < ECS_MAX_ENTITIES; ++idx) {
        if (!ecs_alive_idx(idx)) continue;
        if ((ecs_mask[idx] & (CMP_MASK(CMP_ANIM) | CMP_MASK(CMP_VEL))) !=
            (CMP_MASK(CMP_ANIM) | CMP_MASK(CMP_VEL))) continue;

        cmp_velocity_t* v = &cmp_vel[idx];
        float speed2 = v->x * v->x + v->y * v->y;
        int dir = (int)v->facing.facingDir;
        if (dir < 0 || dir > 7) dir = 0;

        /* Drones always play their hover animation regardless of speed,
           switching between blue (calm) and red (alerted) based on AI state. */
        bool is_drone = (ecs_mask[idx] & CMP_MASK(CMP_AI_ROLE)) != 0 &&
                        cmp_ai_role[idx].role == AI_ROLE_DRONE;

        char anim_name[ANIM_NAME_MAX];
        if (is_drone) {
            const char* color = "blue";
            if ((ecs_mask[idx] & CMP_MASK(CMP_AI_TASK)) != 0) {
                ai_task_type_t t = cmp_ai_task[idx].type;
                if (drone_is_alert_task(t)) color = "red";
            }
            snprintf(anim_name, ANIM_NAME_MAX, "hover_%s_%s", color, k_dir_suffix[dir]);
        } else {
            const float IDLE_SQ = 0.1f * 0.1f;
            const char* state = (speed2 < IDLE_SQ) ? "idle" : "walk";
            const char* prefix = "";
            if ((ecs_mask[idx] & CMP_MASK(CMP_PLAYER)) != 0) {
                prefix = player_anim_prefix_for_holding(cmp_player[idx].currently_holding);
            }
            snprintf(anim_name, ANIM_NAME_MAX, "%s%s_%s", prefix, state, k_dir_suffix[dir]);
        }

        ecs_anim_set_by_name(handle_from_index(idx), anim_name);
    }
}

SYSTEMS_ADAPT_VOID(sys_anim_controller_adapt, sys_anim_controller_impl)
