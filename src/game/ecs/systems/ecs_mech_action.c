#include "game/ecs/ecs_game.h"
#include "game/ai/ai_debug.h"
#include "engine/ecs/core/ecs_core.h"
#include "engine/app/engine_scheduler/engine_scheduler.h"
#include "engine/core/gfx/gfx.h"
#include "engine/services/effects/fx_anim_library.h"
#include "game/ecs/helpers/ecs_player_helpers.h"
#include "game/game_fx_ids.h"
#include "game/game_manager.h"
#include <math.h>

/* Mech action system: runs AFTER task execution to overlay action state onto the mech.
   Owned by: mech_action component (action state, attack phase)
   Reads: ai_task + ai_facts (sight/distance), pos, vel
   Writes: mech_action (action state), spr fx (highlight during buildup)
*/

#define MECH_ZAP_BUILDUP_TIME    2.0f
#define MECH_ZAP_COOLDOWN_TIME   2.0f
#define MECH_POST_ATTACK_LOCK_TIME 1.0f
#define MECH_ZAP_RANGE            64.0f
#define MECH_ZAP_START_RANGE      32.0f

static float mech_dist_to_player(int idx, const cmp_ai_facts_t* facts)
{
    if (!facts->sight.visible_now) return -1.0f;
    int tidx = ent_index_checked(facts->sight.visible_target);
    if (tidx < 0 || (ecs_mask[tidx] & CMP_MASK(CMP_POS)) == 0) return -1.0f;
    float dx = cmp_pos[tidx].x - cmp_pos[idx].x;
    float dy = cmp_pos[tidx].y - cmp_pos[idx].y;
    return sqrtf(dx * dx + dy * dy);
}

static void mech_clear_highlight(int idx)
{
    if ((ecs_mask[idx] & CMP_MASK(CMP_SPR)) == 0) return;
    cmp_spr[idx].fx.highlighted = false;
    cmp_spr[idx].fx.front = false;
}

static void mech_force_stop(ecs_entity_t e, int idx)
{
    cmp_nav_plan_clear(e);
    cmp_nav_intent_clear(e);
    if ((ecs_mask[idx] & CMP_MASK(CMP_VEL)) != 0) {
        cmp_vel[idx].x = 0.0f;
        cmp_vel[idx].y = 0.0f;
    }
}

static void sys_mech_action_impl(float dt)
{
    for (int idx = 0; idx < ECS_MAX_ENTITIES; idx++) {
        if (!ecs_alive_idx(idx)) continue;
        if ((ecs_mask[idx] & CMP_MASK(CMP_MECH_ACTION)) == 0) continue;
        if (ecs_empable_is_disabled_idx(idx)) continue;

        cmp_mech_action_t* action = &cmp_mech_action[idx];
        cmp_ai_facts_t* facts = &cmp_ai_facts[idx];
        cmp_position_t* pos = &cmp_pos[idx];

        bool is_engaging = (ecs_mask[idx] & CMP_MASK(CMP_AI_TASK)) != 0
                           && cmp_ai_task[idx].type == AI_TASK_MECH_ENGAGING;

        switch (action->attack_phase) {
            case MECH_ATTACK_PHASE_NOTHING:
            {
                float dist = mech_dist_to_player(idx, facts);
                AI_LOG(AI_LOG_ACTION, "[%d] mech_action NOTHING: engaging=%d dist=%.1f visible=%d",
                       idx, is_engaging, dist, facts->sight.visible_now);
                if (is_engaging && dist >= 0.0f && dist <= MECH_ZAP_START_RANGE) {
                    action->attack_phase = MECH_ATTACK_PHASE_BUILDUP;
                    action->phase_timer  = MECH_ZAP_BUILDUP_TIME;
                    action->action_type  = MECH_ACTION_ZAP;
                    action->is_acting    = true;
                    AI_LOG(AI_LOG_ACTION, "[%d] zap BUILDUP started (dist=%.1f)", idx, dist);
                }
                break;
            }

            case MECH_ATTACK_PHASE_BUILDUP:
            {
                mech_force_stop(handle_from_index(idx), idx);

                /* Yellow pulse: oscillates faster as buildup completes */
                if ((ecs_mask[idx] & CMP_MASK(CMP_SPR)) != 0) {
                    float t = 1.0f - (action->phase_timer / MECH_ZAP_BUILDUP_TIME);
                    float pulse = 0.5f + 0.5f * sinf(t * 18.0f);
                    int alpha = (int)(160.0f + 90.0f * pulse);
                    cmp_spr[idx].fx.highlighted = true;
                    cmp_spr[idx].fx.front = true;
                    cmp_spr[idx].fx.highlight_thickness = 3 + (int)(pulse * 1.5f);
                    cmp_spr[idx].fx.highlight_color = GFX_COLOR(255, 220, 40, alpha);
                }

                action->phase_timer -= dt;
                if (action->phase_timer <= 0.0f) {
                    action->attack_phase = MECH_ATTACK_PHASE_ATTACK;
                    action->phase_timer  = 0.1f;
                    AI_LOG(AI_LOG_ACTION, "[%d] zap DISCHARGE", idx);
                }
                break;
            }

            case MECH_ATTACK_PHASE_ATTACK:
            {
                mech_force_stop(handle_from_index(idx), idx);
                /* Discharge: one-shot on entry frame */
                (void)fx_anim_library_spawn(GAME_FX_SHOCK_PULSE, (gfx_vec2){ pos->x, pos->y });

                int tidx = ent_index_checked(ecs_find_player());
                if (tidx >= 0 && (ecs_mask[tidx] & CMP_MASK(CMP_POS)) != 0) {
                    float dx = cmp_pos[tidx].x - pos->x;
                    float dy = cmp_pos[tidx].y - pos->y;
                    if (sqrtf(dx * dx + dy * dy) < MECH_ZAP_RANGE) {
                        game_manager_game_over(REASON_MECH_SHOCK);
                    }
                }

                mech_clear_highlight(idx);
                action->attack_phase = MECH_ATTACK_PHASE_COOLDOWN;
                action->phase_timer  = MECH_ZAP_COOLDOWN_TIME;
                break;
            }

            case MECH_ATTACK_PHASE_COOLDOWN:
            {
                const float unlock_after = MECH_ZAP_COOLDOWN_TIME - MECH_POST_ATTACK_LOCK_TIME;
                if (action->phase_timer > unlock_after) {
                    mech_force_stop(handle_from_index(idx), idx);
                }
                action->phase_timer -= dt;
                if (action->phase_timer <= 0.0f) {
                    action->attack_phase = MECH_ATTACK_PHASE_NOTHING;
                    action->action_type  = MECH_ACTION_NONE;
                    action->is_acting    = false;
                    AI_LOG(AI_LOG_ACTION, "[%d] zap COOLDOWN done", idx);
                }
                break;
            }

            default:
                break;
        }
    }
}

SYSTEMS_ADAPT_DT(sys_mech_action_adapt, sys_mech_action_impl)
