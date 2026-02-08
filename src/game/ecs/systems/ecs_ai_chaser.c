#include "game/ecs/ecs_game.h"

#include "engine/app/engine_scheduler/engine_scheduler.h"
#include "game/ecs/helpers/ecs_player_helpers.h"

#include <math.h>
#include "engine/world/world_query.h"

void sys_ai_chaser_impl(float dt)
{
    ecs_entity_t player = ecs_find_player();
    const int player_idx = ent_index_checked(player);

    for (int idx = 0; idx < ECS_MAX_ENTITIES; ++idx) {
        if (!ecs_alive_idx(idx)) continue;
        const ComponentMask req = CMP_MASK(CMP_AI_CHASER) | CMP_MASK(CMP_POS) | CMP_MASK(CMP_VEL);
        if ((ecs_mask[idx] & req) != req) continue;

        cmp_ai_chaser_t* ai = &cmp_ai_chaser[idx];
        if (!ai->home_initialized) {
            ai->home_x = cmp_pos[idx].x;
            ai->home_y = cmp_pos[idx].y;
            ai->last_seen_x = cmp_pos[idx].x;
            ai->last_seen_y = cmp_pos[idx].y;
            ai->home_initialized = true;
        }

        bool player_visible = false;
        float player_x = 0.0f;
        float player_y = 0.0f;

        if (player_idx >= 0 && idx != player_idx && (ecs_mask[player_idx] & CMP_MASK(CMP_POS))) {
            player_x = cmp_pos[player_idx].x;
            player_y = cmp_pos[player_idx].y;
            const float dx = player_x - cmp_pos[idx].x;
            const float dy = player_y - cmp_pos[idx].y;
            const float range = ai->sight_range;
            const bool in_range = (range <= 0.0f) ? true : ((dx * dx + dy * dy) <= range * range);
            float hx = 0.0f;
            float hy = 0.0f;
            if (ecs_mask[idx] & CMP_MASK(CMP_COL)) {
                hx = cmp_col[idx].hx;
                hy = cmp_col[idx].hy;
            }
            player_visible = in_range && world_has_line_of_sight(cmp_pos[idx].x, cmp_pos[idx].y, player_x, player_y, range, hx, hy);
        }

        if (player_visible) {
            ai->last_seen_x = player_x;
            ai->last_seen_y = player_y;

            if (ai->state == AI_CHASER_STATE_IDLE) {
                ai->seen_timer += dt;
                if (ai->seen_timer >= ai->spot_delay_sec) {
                    ai->state = AI_CHASER_STATE_CHASE;
                }
            } else {
                ai->seen_timer = ai->spot_delay_sec;
                ai->state = AI_CHASER_STATE_CHASE;
            }
        } else if (ai->state == AI_CHASER_STATE_IDLE) {
            ai->seen_timer = 0.0f;
        } else if (ai->state == AI_CHASER_STATE_CHASE) {
            ai->state = AI_CHASER_STATE_INVESTIGATE;
        }

        switch (ai->state) {
            case AI_CHASER_STATE_IDLE:
                cmp_nav_intent_clear(handle_from_index(idx));
                break;
            case AI_CHASER_STATE_CHASE:
                (void)cmp_nav_intent_set_goal_world(handle_from_index(idx), ai->last_seen_x, ai->last_seen_y, ai->move_speed, ai->arrival_radius);
                break;
            case AI_CHASER_STATE_INVESTIGATE:
                (void)cmp_nav_intent_set_goal_world(handle_from_index(idx), ai->last_seen_x, ai->last_seen_y, ai->move_speed, ai->arrival_radius);
                if ((ecs_mask[idx] & CMP_MASK(CMP_NAV_INTENT)) &&
                    (cmp_nav_intent[idx].status == NAV_INTENT_REACHED || cmp_nav_intent[idx].status == NAV_INTENT_FAILED)) {
                    ai->state = AI_CHASER_STATE_RETURN_HOME;
                }
                break;
            case AI_CHASER_STATE_RETURN_HOME:
                (void)cmp_nav_intent_set_goal_world(handle_from_index(idx), ai->home_x, ai->home_y, ai->move_speed, ai->arrival_radius);
                if ((ecs_mask[idx] & CMP_MASK(CMP_NAV_INTENT)) &&
                    (cmp_nav_intent[idx].status == NAV_INTENT_REACHED || cmp_nav_intent[idx].status == NAV_INTENT_FAILED)) {
                    ai->state = AI_CHASER_STATE_IDLE;
                    ai->seen_timer = 0.0f;
                }
                break;
            default:
                ai->state = AI_CHASER_STATE_IDLE;
                ai->seen_timer = 0.0f;
                cmp_nav_intent_clear(handle_from_index(idx));
                break;
        }
    }
}

SYSTEMS_ADAPT_DT(sys_ai_chaser_adapt, sys_ai_chaser_impl)
