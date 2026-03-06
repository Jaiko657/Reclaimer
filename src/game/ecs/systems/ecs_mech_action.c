#include "game/ecs/ecs_game.h"
#include "game/ai/ai_debug.h"
#include "engine/ecs/ecs_core.h"
#include "engine/app/engine_scheduler/engine_scheduler.h"
#include "engine/services/toast/toast.h"
#include "game/ecs/helpers/ecs_player_helpers.h"
#include <math.h>

/* Mech action system: runs AFTER FSM to override nav based on action state.
   Owned by: mech_action component (action state, attack phase)
   Reads: ai_state (FSM state), ai_facts (distance/target), pos (freeze position)
   Writes: mech_action (action state), nav_intent (freeze goal if acting), target velocity (knockback)
*/

/* Attack parameters (hard-coded for now) */
#define MECH_KNOCKBACK_BUILDUP_TIME   0.3f
#define MECH_KNOCKBACK_ATTACK_TIME    0.1f
#define MECH_KNOCKBACK_COOLDOWN_TIME  1.0f
#define MECH_KNOCKBACK_FORCE          1800.0f
#define MECH_ATTACK_DISTANCE          100.0f  /* max range to attack from */
#define MECH_STANDOFF_DISTANCE        50.0f   /* preferred distance to maintain */

/* Knockback attack state machine */
static void sys_mech_action_impl(void)
{
    for (int idx = 0; idx < ECS_MAX_ENTITIES; idx++) {
        if (!ecs_alive_idx(idx)) continue;
        if ((ecs_mask[idx] & CMP_MASK(CMP_MECH_ACTION)) == 0) continue;
        if (ecs_empable_is_disabled_idx(idx)) continue;

        cmp_mech_action_t* action = &cmp_mech_action[idx];
        cmp_ai_state_t* state = &cmp_ai_state[idx];
        cmp_ai_facts_t* facts = &cmp_ai_facts[idx];
        cmp_position_t* pos = &cmp_pos[idx];
        ecs_entity_t e = handle_from_index(idx);

        const float dt = 0.016f;  /* ~60fps */

        /* Calculate distance to target if engaged and can see */
        float target_dist = -1.0f;
        if (state->state == AI_STATE_ENGAGED
            && facts->sight.visible_now
            && facts->sight.visible_target_loc.has_position) {
            float dx = facts->sight.visible_target_loc.x - pos->x;
            float dy = facts->sight.visible_target_loc.y - pos->y;
            target_dist = sqrtf(dx * dx + dy * dy);
        }

        /* If target within standoff distance, freeze nav and attack repeatedly */
        if (target_dist >= 0.0f && target_dist < MECH_STANDOFF_DISTANCE) {
            cmp_nav_intent_set_goal_world(e, pos->x, pos->y, 0.0f);
        }

        /* Phase state machine */
        switch (action->attack_phase) {
            case MECH_ATTACK_PHASE_NOTHING:
                /* Check if should start buildup attack */
                /* Attack if target is within attack range and engaged */
                if (target_dist >= 0.0f && target_dist < MECH_ATTACK_DISTANCE) {
                    action->attack_phase = MECH_ATTACK_PHASE_BUILDUP;
                    action->phase_timer = MECH_KNOCKBACK_BUILDUP_TIME;
                    action->action_type = MECH_ACTION_KNOCKBACK;
                    action->is_acting = true;

                    AI_LOG(AI_LOG_ACTION, "[%d] knockback attack BUILDUP started (dist=%.1f)", idx, target_dist);
                    ui_toast(2.0f, "MECH BUILDUP!");
                }
                break;

            case MECH_ATTACK_PHASE_BUILDUP:
                action->phase_timer -= dt;
                if (action->phase_timer <= 0.0f) {
                    action->attack_phase = MECH_ATTACK_PHASE_ATTACK;
                    action->phase_timer = MECH_KNOCKBACK_ATTACK_TIME;

                    AI_LOG(AI_LOG_ACTION, "[%d] knockback attack ATTACK started", idx);
                    ui_toast(2.0f, "MECH HIT!");
                }
                break;

            case MECH_ATTACK_PHASE_ATTACK:
                /* Apply knockback force every frame during attack phase for smooth pushing */
                if (facts->sight.visible_now) {
                    int target_idx = ent_index_checked(ecs_find_player());
                    if (target_idx >= 0 && ecs_alive_idx(target_idx) && (ecs_mask[target_idx] & CMP_MASK(CMP_VEL))) {
                        float dx = cmp_pos[target_idx].x - pos->x;
                        float dy = cmp_pos[target_idx].y - pos->y;
                        float dist = sqrtf(dx * dx + dy * dy);

                        if (dist > 0.001f) {
                            /* Normalize and apply knockback force (scale by dt for smooth accumulation) */
                            float nx = dx / dist;
                            float ny = dy / dist;
                            float impulse = (MECH_KNOCKBACK_FORCE * dt) / MECH_KNOCKBACK_ATTACK_TIME;
                            cmp_vel[target_idx].x += nx * impulse;
                            cmp_vel[target_idx].y += ny * impulse;

                            AI_LOG(AI_LOG_ACTION, "[%d] knockback pushing (vel=%.1f, %.1f)",
                                   idx, cmp_vel[target_idx].x, cmp_vel[target_idx].y);
                        }
                    }
                }

                action->phase_timer -= dt;
                if (action->phase_timer <= 0.0f) {
                    action->attack_phase = MECH_ATTACK_PHASE_COOLDOWN;
                    action->phase_timer = MECH_KNOCKBACK_COOLDOWN_TIME;

                    AI_LOG(AI_LOG_ACTION, "[%d] knockback attack COOLDOWN started", idx);
                }
                break;

            case MECH_ATTACK_PHASE_COOLDOWN:
                action->phase_timer -= dt;
                if (action->phase_timer <= 0.0f) {
                    action->attack_phase = MECH_ATTACK_PHASE_NOTHING;
                    action->action_type = MECH_ACTION_NONE;
                    action->is_acting = false;

                    AI_LOG(AI_LOG_ACTION, "[%d] knockback attack COMPLETED", idx);
                }
                break;

            default:
                break;
        }
    }
}

SYSTEMS_ADAPT_VOID(sys_mech_action_adapt, sys_mech_action_impl)
