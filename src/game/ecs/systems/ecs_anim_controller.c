#include "game/ecs/ecs_game.h"
#include "engine/app/engine_scheduler/engine_scheduler.h"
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

static bool mech_is_charging_action(int idx)
{
    if ((ecs_mask[idx] & CMP_MASK(CMP_MECH_ACTION)) == 0) return false;
    const cmp_mech_action_t* action = &cmp_mech_action[idx];
    return action->action_type == MECH_ACTION_ZAP &&
           action->attack_phase == MECH_ATTACK_PHASE_BUILDUP;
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

static facing_t s_thief_lr_facing[ECS_MAX_ENTITIES];
static uint32_t s_thief_lr_gen[ECS_MAX_ENTITIES];
static bool s_thief_lr_valid[ECS_MAX_ENTITIES];

static facing_t side_from_facing(facing_t dir)
{
    switch (dir) {
        case DIR_NORTHEAST:
        case DIR_EAST:
        case DIR_SOUTHEAST:
            return DIR_EAST;
        case DIR_NORTHWEST:
        case DIR_WEST:
        case DIR_SOUTHWEST:
            return DIR_WEST;
        default:
            return DIR_EAST;
    }
}

static facing_t thief_side_for_anim(int idx, const cmp_velocity_t* v)
{
    if (idx < 0 || idx >= ECS_MAX_ENTITIES || !v) return DIR_EAST;

    ecs_entity_t self = handle_from_index(idx);
    if (!s_thief_lr_valid[idx] || s_thief_lr_gen[idx] != self.gen) {
        s_thief_lr_gen[idx] = self.gen;
        s_thief_lr_facing[idx] = side_from_facing(v->facing.facingDir);
        s_thief_lr_valid[idx] = true;
    }

    const float HORIZONTAL_EPS = 0.01f;
    if (v->x > HORIZONTAL_EPS) {
        s_thief_lr_facing[idx] = DIR_EAST;
    } else if (v->x < -HORIZONTAL_EPS) {
        s_thief_lr_facing[idx] = DIR_WEST;
    }

    return s_thief_lr_facing[idx];
}

static const char* movement_alarm_anim_for_state(const cmp_movement_alarm_t* alarm)
{
    if (!alarm) return "sensor_sleep_idle";

    switch (alarm->state) {
        case ALARM_STATE_PASSIVE:
            return "sensor_sleep_idle";
        case ALARM_STATE_WARMUP:
            return "sensor_wakeup";
        case ALARM_STATE_ACTIVE:
            return "sensor_scan_active";
        case ALARM_STATE_ALERTED:
            return "sensor_alerted";
        case ALARM_STATE_COOLDOWN:
            return alarm->cooldown_from_alert ? "sensor_cooldown_alerted" : "sensor_cooldown";
    }

    return "sensor_sleep_idle";
}

static void sys_anim_controller_impl(void)
{
    for (int idx = 0; idx < ECS_MAX_ENTITIES; ++idx) {
        if (!ecs_alive_idx(idx)) continue;

        if ((ecs_mask[idx] & (CMP_MASK(CMP_ANIM) | CMP_MASK(CMP_MOVEMENT_ALARM))) ==
            (CMP_MASK(CMP_ANIM) | CMP_MASK(CMP_MOVEMENT_ALARM))) {
            const char* alarm_anim = movement_alarm_anim_for_state(&cmp_movement_alarm[idx]);
            ecs_anim_set_by_name(handle_from_index(idx), alarm_anim);
            continue;
        }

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
        bool is_mech = (ecs_mask[idx] & CMP_MASK(CMP_AI_ROLE)) != 0 &&
                       cmp_ai_role[idx].role == AI_ROLE_MECH;
        bool is_thief = (ecs_mask[idx] & CMP_MASK(CMP_AI_ROLE)) != 0 &&
                        cmp_ai_role[idx].role == AI_ROLE_THIEF;

        char anim_name[ANIM_NAME_MAX];
        if (is_drone) {
            const char* color = "blue";
            if ((ecs_mask[idx] & CMP_MASK(CMP_AI_TASK)) != 0) {
                ai_task_type_t t = cmp_ai_task[idx].type;
                if (drone_is_alert_task(t)) color = "red";
            }
            snprintf(anim_name, ANIM_NAME_MAX, "hover_%s_%s", color, k_dir_suffix[dir]);
        } else if (is_mech && mech_is_charging_action(idx)) {
            snprintf(anim_name, ANIM_NAME_MAX, "charging_%s", k_dir_suffix[dir]);
        } else if (is_thief) {
            facing_t side = thief_side_for_anim(idx, v);
            bool is_stealing = ((ecs_mask[idx] & CMP_MASK(CMP_AI_TASK)) != 0) &&
                               (cmp_ai_task[idx].type == AI_TASK_STEAL);

            if (is_stealing) {
                snprintf(anim_name, ANIM_NAME_MAX, "steal_%c",
                         side == DIR_WEST ? 'w' : 'e');
            } else {
                const float IDLE_SQ = 0.1f * 0.1f;
                const char* state = (speed2 < IDLE_SQ) ? "idle" : "walk";
                snprintf(anim_name, ANIM_NAME_MAX, "%s_%c", state,
                         side == DIR_WEST ? 'w' : 'e');
            }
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
