#include "game/ecs/ecs_game.h"
#include "game/navigation/location_point.h"
#include "game/ai/ai_debug.h"

#include "engine/app/engine_scheduler/engine_scheduler.h"
#include "engine/ecs/ecs_core.h"
#include "engine/world/world_areas.h"
#include "engine/world/world_query.h"
#include "engine/services/navigation/navigation.h"
#include "engine/core/logger/logger.h"

#include <math.h>

#if DEBUG_BUILD
static const char* ai_state_str(ai_state_t s)
{
    switch (s) {
        case AI_STATE_IDLE:          return "IDLE";
        case AI_STATE_PATROL:        return "PATROL";
        case AI_STATE_SUSPICIOUS:    return "SUSPICIOUS";
        case AI_STATE_INVESTIGATING: return "INVESTIGATING";
        case AI_STATE_SEARCHING:     return "SEARCHING";
        case AI_STATE_ENGAGED:       return "ENGAGED";
        case AI_STATE_RETURNING:     return "RETURNING";
        default:                     return "?";
    }
}

static const char* fsm_entity_label(int idx)
{
    if ((ecs_mask[idx] & CMP_MASK(CMP_NAME)) && cmp_name[idx].name[0])
        return cmp_name[idx].name;
    return "(unnamed)";
}
#endif

/* ── ai_fsm_transition ────────────────────────────────────────────────────
 * Single authority for writing ai->state. Also signals task lifecycle when
 * a navigation-driven phase completes (mech HUNT → COMPLETED). */
static void ai_fsm_transition(int idx, cmp_ai_state_t* ai, cmp_ai_facts_t* facts,
                               ai_state_t new_state)
{
    if (ai->state == new_state) return;

#if DEBUG_BUILD
    AI_LOG(AI_LOG_TRANSITION,
           "%s %s -> %s (timer=%.2fs target_room=%d target_valid=%d can_see=%d)",
           fsm_entity_label(idx),
           ai_state_str(ai->state), ai_state_str(new_state),
           ai->state_timer,
           (int)location_area_room_for_graph(&facts->target.area),
           facts->target_valid ? 1 : 0,
           facts->can_see_target ? 1 : 0);
#else
    (void)idx;
#endif

    ai->prev_state  = ai->state;
    ai->state       = new_state;
    ai->state_timer = 0.0f;

    if (new_state == AI_STATE_RETURNING)
        facts->target_valid = false;

    if (new_state != AI_STATE_SEARCHING) {
        ai->search_goal_active = false;
        ai->search_point_index = 0;
    }
    if (new_state != AI_STATE_PATROL) {
        ai->patrol_goal_active = false;
        ai->patrol_pause_timer = 0.0f;
    }
    if (new_state != AI_STATE_ENGAGED) {
        facts->seen_timer = 0.0f;
    }

    /* Signal task lifecycle: if a mech is hunting and the FSM moves to a
       terminal state (RETURNING or PATROL), the hunt is over. */
    if ((new_state == AI_STATE_RETURNING || new_state == AI_STATE_PATROL) &&
        (ecs_mask[idx] & (CMP_MASK(CMP_AI_TASK) | CMP_MASK(CMP_AI_TASK_META))) ==
                         (CMP_MASK(CMP_AI_TASK) | CMP_MASK(CMP_AI_TASK_META))) {
        if (cmp_ai_task[idx].type == AI_TASK_MECH_HUNT &&
            cmp_ai_task_meta[idx].status == AI_TASK_STATUS_RUNNING) {
            cmp_ai_task_meta[idx].status = AI_TASK_STATUS_COMPLETED;
        }
    }
}

static uint32_t ai_rand_next(cmp_ai_state_t* ai)
{
    ai->rng_state = ai->rng_state * 1664525u + 1013904223u;
    return ai->rng_state;
}

static float ai_rand_unit(cmp_ai_state_t* ai)
{
    return (float)(ai_rand_next(ai) & 0x00ffffffu) / 16777215.0f;
}

static bool ai_room_lookup(int room_id, const area_room_t** out_room)
{
    const world_areas_t* areas = world_areas_get();
    if (!areas) return false;

    for (int i = 0; i < areas->room_count; ++i) {
        if (areas->rooms[i].id != room_id) continue;
        if (out_room) *out_room = &areas->rooms[i];
        return true;
    }
    return false;
}

static bool ai_room_center(int room_id, float* out_x, float* out_y)
{
    const area_room_t* room = NULL;
    if (!ai_room_lookup(room_id, &room) || !out_x || !out_y) return false;

    *out_x = room->bounds_x + room->bounds_w * 0.5f;
    *out_y = room->bounds_y + room->bounds_h * 0.5f;
    return true;
}

static bool ai_room_random_point(cmp_ai_state_t* ai, int room_id, float* out_x, float* out_y)
{
    const area_room_t* room = NULL;
    if (!ai_room_lookup(room_id, &room) || !out_x || !out_y) return false;

    const float inset = 24.0f;
    float min_x = room->bounds_x + inset;
    float min_y = room->bounds_y + inset;
    float max_x = room->bounds_x + room->bounds_w - inset;
    float max_y = room->bounds_y + room->bounds_h - inset;

    if (max_x <= min_x || max_y <= min_y) {
        if (!ai_room_center(room_id, out_x, out_y)) return false;
        if (world_areas_door_at_point(*out_x, *out_y) != NULL) return false;
        {
            room_id_t r = ROOM_ID_INVALID;
            world_areas_point_kind_t k =
                world_areas_room_at_point(*out_x, *out_y, &r);
            if (!(k == WORLD_AREAS_POINT_IN_ROOM
                  && (int)r == room_id))
                return false;
        }
        return true;
    }

    for (int attempt = 0; attempt < 56; ++attempt) {
        float x = min_x + (max_x - min_x) * ai_rand_unit(ai);
        float y = min_y + (max_y - min_y) * ai_rand_unit(ai);
        if (world_areas_door_at_point(x, y) != NULL) continue;
        {
            room_id_t r = ROOM_ID_INVALID;
            world_areas_point_kind_t k = world_areas_room_at_point(x, y, &r);
            if (!(k == WORLD_AREAS_POINT_IN_ROOM
                  && (int)r == room_id))
                continue;
        }
        *out_x = x;
        *out_y = y;
        return true;
    }

    float cx = room->bounds_x + room->bounds_w * 0.5f;
    float cy = room->bounds_y + room->bounds_h * 0.5f;
    {
        room_id_t r = ROOM_ID_INVALID;
        world_areas_point_kind_t k = world_areas_room_at_point(cx, cy, &r);
        if (world_areas_door_at_point(cx, cy) == NULL
            && k == WORLD_AREAS_POINT_IN_ROOM
            && (int)r == room_id) {
            *out_x = cx;
            *out_y = cy;
            return true;
        }
    }

    return false;
}

#define AI_PATROL_NAV_FAIL_GIVE_UP 10

static int ai_entity_room_for_plan(float px, float py, const cmp_nav_plan_t* plan)
{
    room_id_t rid = ROOM_ID_INVALID;
    world_areas_point_kind_t k = world_areas_room_at_point(px, py, &rid);
    if (k == WORLD_AREAS_POINT_IN_ROOM)
        return (int)rid;

    const area_door_t* door = world_areas_door_at_point(px, py);
    if (door) {
        if (plan && plan->route_valid
            && plan->strategic_step_index < plan->strategic_route.count) {
            int step_room = plan->strategic_route.steps[plan->strategic_step_index].room_id;
            if (step_room == door->room_a || step_room == door->room_b)
                return step_room;
        }
        return door->room_a;
    }
    return -1;
}

static bool ai_patrol_point_reached(int idx, int goal_room, float goal_x, float goal_y,
                                    const cmp_nav_plan_t* plan, const cmp_nav_intent_t* nav)
{
    (void)nav;
    if (!plan || !plan->route_valid || plan->strategic_route.count <= 0)
        return false;
    if (plan->strategic_step_index < plan->strategic_route.count - 1)
        return false;

    float px = cmp_pos[idx].x;
    float py = cmp_pos[idx].y;
    if (world_areas_door_at_point(px, py) != NULL)
        return false;

    int firm_room = ai_entity_room_for_plan(px, py, plan);
    if (firm_room >= 0 && firm_room != goal_room)
        return false;

    float r = 1.0f;
    float dx = px - goal_x;
    float dy = py - goal_y;
    return dx * dx + dy * dy <= r * r;
}

static bool ai_investigation_point_reached(int idx, const cmp_ai_facts_t* facts,
                                           const cmp_nav_plan_t* plan,
                                           const cmp_nav_intent_t* nav)
{
    (void)nav;
    if (!facts->target_valid || !plan || !plan->route_valid || plan->strategic_route.count <= 0)
        return false;
    if (plan->strategic_step_index < plan->strategic_route.count - 1)
        return false;

    float px = cmp_pos[idx].x;
    float py = cmp_pos[idx].y;
    if (world_areas_door_at_point(px, py) != NULL)
        return false;

    int firm_room = ai_entity_room_for_plan(px, py, plan);
    if (firm_room >= 0
        && !location_area_contains_graph_room(&facts->target.area, firm_room))
        return false;

    float gx, gy;
    if (!location_point_resolve_for_nav(&facts->target, &gx, &gy))
        return false;

    float r = 1.0f;
    float dx = px - gx;
    float dy = py - gy;
    return dx * dx + dy * dy <= r * r;
}

static bool ai_home_point_reached(int idx, const cmp_ai_state_t* ai,
                                  const cmp_nav_plan_t* plan, const cmp_nav_intent_t* nav)
{
    (void)nav;
    if (!plan || !plan->route_valid || plan->strategic_route.count <= 0)
        return false;
    if (plan->strategic_step_index < plan->strategic_route.count - 1)
        return false;

    float px = cmp_pos[idx].x;
    float py = cmp_pos[idx].y;
    if (world_areas_door_at_point(px, py) != NULL)
        return false;

    int firm_room = ai_entity_room_for_plan(px, py, plan);
    if (firm_room >= 0 && ai->home_room >= 0 && firm_room != ai->home_room)
        return false;

    float r = 1.0f;
    float dx = px - ai->home_x;
    float dy = py - ai->home_y;
    return dx * dx + dy * dy <= r * r;
}

static void ai_plan_nav_location(ecs_entity_t e, int current_room,
                                 const location_point_t* loc, nav_goal_rule_t rule)
{
    (void)current_room;
    int idx = ent_index_checked(e);
    if (idx < 0) return;

    if (!loc || !location_point_strategic_valid(loc)) {
        cmp_nav_plan_clear(e);
        cmp_nav_intent_clear(e);
        return;
    }

    cmp_nav_plan_set_goal_with_rule(e, *loc, rule);
}

static float ai_patrol_pause_duration(const cmp_ai_patrol_t* patrol, cmp_ai_state_t* ai)
{
    if (patrol->patrol_pause_max_sec <= patrol->patrol_pause_min_sec) {
        return patrol->patrol_pause_min_sec;
    }
    const float t = ai_rand_unit(ai);
    return patrol->patrol_pause_min_sec + (patrol->patrol_pause_max_sec - patrol->patrol_pause_min_sec) * t;
}

static bool ai_choose_patrol_room(int current_room, const cmp_ai_patrol_t* patrol,
                                  cmp_ai_state_t* ai, int* out_room)
{
    if (!room_graph_ready() || !out_room) return false;

    int candidates[ROOM_GRAPH_MAX_ROOMS];
    int candidate_count = 0;

    if (patrol->patrol_hops == 0) {
        if (ai->home_room < 0) return false;
        candidates[candidate_count++] = ai->home_room;
    } else if (patrol->patrol_hops < 0) {
        const int count = room_graph_node_count();
        for (int i = 0; i < count && candidate_count < ROOM_GRAPH_MAX_ROOMS; ++i) {
            int room_id = -1;
            room_graph_node_info(i, &room_id, NULL, NULL);
            if (room_id >= 0) candidates[candidate_count++] = room_id;
        }
    } else {
        room_graph_room_list_t rooms = {0};
        if (!room_graph_get_rooms_within_distance(ai->home_room, patrol->patrol_hops, &rooms)) {
            return false;
        }
        for (int i = 0; i < rooms.count && candidate_count < ROOM_GRAPH_MAX_ROOMS; ++i) {
            candidates[candidate_count++] = rooms.room_ids[i];
        }
    }

    if (candidate_count == 0) return false;

    int filtered[ROOM_GRAPH_MAX_ROOMS];
    int filtered_count = 0;
    for (int i = 0; i < candidate_count; ++i) {
        const int room_id = candidates[i];
        if (candidate_count > 1 && room_id == current_room) continue;
        if (candidate_count > 2 && room_id == ai->patrol_prev_room) continue;
        filtered[filtered_count++] = room_id;
    }

    if (filtered_count == 0) {
        for (int i = 0; i < candidate_count; ++i) {
            filtered[filtered_count++] = candidates[i];
        }
    }

    *out_room = filtered[(int)(ai_rand_next(ai) % (uint32_t)filtered_count)];
    return true;
}

static void ai_choose_patrol_goal(int idx, int current_room, const cmp_ai_patrol_t* patrol,
                                  cmp_ai_state_t* ai)
{
    int patrol_room = -1;
    if (!ai_choose_patrol_room(current_room, patrol, ai, &patrol_room)) return;

    float patrol_x = cmp_pos[idx].x;
    float patrol_y = cmp_pos[idx].y;
    if (!ai_room_center(patrol_room, &patrol_x, &patrol_y)) {
        if (!ai_room_random_point(ai, patrol_room, &patrol_x, &patrol_y)) {
            return;
        }
    }

    ai->patrol_goal_room   = patrol_room;
    ai->patrol_goal_x      = patrol_x;
    ai->patrol_goal_y      = patrol_y;
    ai->patrol_goal_active = true;
}

static void ai_choose_search_goal(int current_room, cmp_ai_state_t* ai,
                                  const cmp_ai_facts_t* facts)
{
    ai->search_goal_active = false;

    if (!facts->target_valid
        || !location_area_contains_graph_room(&facts->target.area, current_room))
        return;

    int search_room = (int)location_area_room_for_graph(&facts->target.area);
    if (search_room < 0) return;

    float goal_x, goal_y;
    if (ai->search_point_index == 0) {
        if (!location_point_resolve_for_nav(&facts->target, &goal_x, &goal_y))
            return;
    } else if (!ai_room_random_point(ai, search_room, &goal_x, &goal_y)) {
        return;
    }

    ai->search_goal_x      = goal_x;
    ai->search_goal_y      = goal_y;
    ai->search_goal_active = true;
}

static void ai_fsm_update_transitions(int idx, cmp_ai_state_t* ai, cmp_ai_facts_t* facts,
                                      int current_room, float dt,
                                      const cmp_nav_intent_t* nav,
                                      const cmp_nav_plan_t* plan)
{
    (void)current_room;
    ai->state_timer += dt;

    /* ── Arbitrator interrupt (highest priority — FSM executes it immediately) */
    if (ai->arb.interrupt_pending) {
        if (ai->arb.interrupt_nav_valid) {
            facts->target       = ai->arb.interrupt_nav_target;
            facts->target_valid = true;
            ai->search_goal_active = false;
            ai->patrol_goal_active = false;
            facts->seen_timer      = 0.0f;
            if (ai->arb.interrupt_timeout > 0.0f)
                ai->investigate_timeout = ai->arb.interrupt_timeout;
        }
        ai_fsm_transition(idx, ai, facts, ai->arb.interrupt_target);
        if ((ecs_mask[idx] & CMP_MASK(CMP_AI_TASK_META)) != 0 &&
            cmp_ai_task_meta[idx].status == AI_TASK_STATUS_SUSPENDED) {
            cmp_ai_task_meta[idx].resume_requested = true;
        }
        ai->arb.interrupt_pending = false;
        ai->arb.interrupt_from_task = false;
        ai->state_timer = 0.0f;
        return;
    }

    /* ── Sight-driven ENGAGED transition */
    bool allow_sight_interrupt = true;
    if ((ecs_mask[idx] & CMP_MASK(CMP_AI_TASK_META)) != 0) {
        const ai_task_policy_t* pol = &cmp_ai_task_meta[idx].policy;
        if (pol->active && (pol->blocked_mask & PERCEPT_MASK_SIGHT) != 0) {
            allow_sight_interrupt = false;
        }
    }

    if (facts->can_see_target && allow_sight_interrupt) {
        facts->seen_timer += dt;
        if (ai->state != AI_STATE_ENGAGED) {
            ai_fsm_transition(idx, ai, facts, AI_STATE_ENGAGED);
        }
        return;
    }

    facts->seen_timer = 0.0f;

    switch (ai->state) {
        case AI_STATE_IDLE:
            break;

        case AI_STATE_PATROL:
            break;

        case AI_STATE_SUSPICIOUS:
            if (ai->state_timer >= ai->suspicious_timeout) {
                if (facts->target_valid) ai_fsm_transition(idx, ai, facts, AI_STATE_INVESTIGATING);
                else                     ai_fsm_transition(idx, ai, facts, AI_STATE_PATROL);
            }
            break;

        case AI_STATE_INVESTIGATING: {
            bool task_locks_investigating = false;
            if ((ecs_mask[idx] & CMP_MASK(CMP_AI_TASK)) != 0 &&
                (cmp_ai_task[idx].type == AI_TASK_DRONE_RADIO
                 || cmp_ai_task[idx].type == AI_TASK_DRONE_WAIT
                 || cmp_ai_task[idx].type == AI_TASK_DRONE_RETURN)) {
                task_locks_investigating = true;
            }

            if (!facts->target_valid) {
                ai_fsm_transition(idx, ai, facts, AI_STATE_RETURNING);
            } else if (!task_locks_investigating &&
                       nav && nav->status == NAV_INTENT_FAILED && nav->fail_count >= 3) {
                ai_fsm_transition(idx, ai, facts, AI_STATE_SEARCHING);
            } else if (!task_locks_investigating &&
                       nav && plan && ai_investigation_point_reached(idx, facts, plan, nav)) {
                ai_fsm_transition(idx, ai, facts, AI_STATE_SEARCHING);
            } else if (!task_locks_investigating &&
                       ai->state_timer > ai->investigate_timeout) {
                ai_fsm_transition(idx, ai, facts, AI_STATE_SEARCHING);
            }
            break;
        }

        case AI_STATE_SEARCHING:
            if (!facts->target_valid || ai->state_timer > ai->search_timeout) {
                ai_fsm_transition(idx, ai, facts, AI_STATE_RETURNING);
            }
            break;

        case AI_STATE_ENGAGED:
            /* Default: lost sight -> cool down. Thief steal/hide force can_see_target=false
             * while still at/fleeing TARDAS; dropping to SUSPICIOUS clears nav and later
             * sends INVESTIGATING at facts->target (hide room), so loot drops mid-route
             * far from the machine. Stay ENGAGED until the task leaves those phases.
             * Drone SPOT uses the same hold: it freezes movement for its pause window
             * before escalating to RADIO. */
            if ((ecs_mask[idx] & CMP_MASK(CMP_AI_TASK)) != 0 &&
                (cmp_ai_task[idx].type == AI_TASK_THIEF_STEAL ||
                 cmp_ai_task[idx].type == AI_TASK_THIEF_HIDE ||
                 cmp_ai_task[idx].type == AI_TASK_DRONE_SPOT)) {
                break;
            }
            ai_fsm_transition(idx, ai, facts, AI_STATE_SUSPICIOUS);
            break;

        case AI_STATE_RETURNING:
            break;

        default:
            ai_fsm_transition(idx, ai, facts, AI_STATE_IDLE);
            break;
    }
}

static void ai_fsm_update_goal(int idx, int current_room, float dt,
                               const cmp_ai_patrol_t* patrol, cmp_ai_state_t* ai,
                               cmp_ai_facts_t* facts)
{
    cmp_nav_intent_t* nav = &cmp_nav_intent[idx];
    ecs_entity_t e = handle_from_index(idx);

    nav_goal_rule_t chase_rule = NAV_GOAL_EXACT_POINT;
    if ((ecs_mask[idx] & CMP_MASK(CMP_AI_TASK)) != 0
        && cmp_ai_task[idx].type == AI_TASK_MECH_HUNT) {
        /* Mech hunt can also target stale points near doorway edges. */
        chase_rule = NAV_GOAL_REACHABLE_NEAR_POINT;
    }

    switch (ai->state) {
        case AI_STATE_IDLE:
            cmp_nav_plan_clear(e);
            cmp_nav_intent_clear(e);
            ai->patrol_goal_active = false;
            ai->search_goal_active = false;
            break;

        case AI_STATE_PATROL:
            if (ai->patrol_pause_timer > 0.0f) {
                ai->patrol_pause_timer -= dt;
                if (ai->patrol_pause_timer < 0.0f) ai->patrol_pause_timer = 0.0f;
                cmp_nav_plan_clear(e);
                cmp_nav_intent_clear(e);
                break;
            }

            if (ai->patrol_goal_active) {
                nav->stuck_timeout_sec   = 3.5f;
                nav->repath_cooldown_sec = 0.4f;
            }

            if (ai->patrol_goal_active &&
                ai_patrol_point_reached(idx,
                                        ai->patrol_goal_room,
                                        ai->patrol_goal_x,
                                        ai->patrol_goal_y,
                                        &cmp_nav_plan[idx], nav)) {
                ai->patrol_prev_room   = ai->patrol_goal_room;
                ai->patrol_goal_active = false;
                ai->patrol_pause_timer = patrol ? ai_patrol_pause_duration(patrol, ai) : 0.0f;
                cmp_nav_plan_clear(e);
                cmp_nav_intent_clear(e);
                break;
            }

            if (ai->patrol_goal_active && nav->status == NAV_INTENT_FAILED) {
                if (nav->fail_count >= AI_PATROL_NAV_FAIL_GIVE_UP) {
                    ai->patrol_prev_room   = ai->patrol_goal_room;
                    ai->patrol_goal_active = false;
                    ai->patrol_pause_timer = patrol ? ai_patrol_pause_duration(patrol, ai) : 0.0f;
                    cmp_nav_plan_clear(e);
                    cmp_nav_intent_clear(e);
                } else {
#if DEBUG_BUILD
                    if (ai_debug_get_logging()) {
                        const char* label = "(unnamed)";
                        if ((ecs_mask[idx] & CMP_MASK(CMP_NAME)) && cmp_name[idx].name[0])
                            label = cmp_name[idx].name;
                        LOGC(LOGCAT_NAV, LOG_LVL_DEBUG,
                             "repath %s reason=patrol_retry_same_goal fails=%d room=%d",
                             label, nav->fail_count, current_room);
                    }
#endif
                    nav->status = NAV_INTENT_PENDING;
                    nav_path_reset(&nav->path);
                }
                break;
            }

            if (!ai->patrol_goal_active && patrol) {
                ai_choose_patrol_goal(idx, current_room, patrol, ai);
            }

            if (ai->patrol_goal_active) {
                cmp_nav_plan_set_goal(e, location_point_room(
                    ai->patrol_goal_room, ai->patrol_goal_x, ai->patrol_goal_y));
            } else {
                cmp_nav_plan_clear(e);
                cmp_nav_intent_clear(e);
            }
            break;

        case AI_STATE_SUSPICIOUS:
            cmp_nav_plan_clear(e);
            cmp_nav_intent_clear(e);
            break;

        case AI_STATE_INVESTIGATING:
            if (!facts->target_valid) {
                cmp_nav_plan_clear(e);
                cmp_nav_intent_clear(e);
                break;
            }
            ai_plan_nav_location(e, current_room, &facts->target, chase_rule);
            break;

        case AI_STATE_SEARCHING:
            if (!facts->target_valid) {
                cmp_nav_plan_clear(e);
                cmp_nav_intent_clear(e);
                break;
            }

            if (!location_area_contains_graph_room(&facts->target.area, current_room)) {
                ai_plan_nav_location(e, current_room, &facts->target, chase_rule);
                break;
            }

            if (ai->search_goal_active &&
                (nav->status == NAV_INTENT_REACHED || nav->status == NAV_INTENT_FAILED)) {
                ai->search_goal_active = false;
                ai->search_point_index++;
            }

            if (!ai->search_goal_active) {
                ai_choose_search_goal(current_room, ai, facts);
            }

            if (ai->search_goal_active) {
                cmp_nav_plan_set_goal(e, location_point_room(
                    location_area_room_for_graph(&facts->target.area),
                    ai->search_goal_x, ai->search_goal_y));
            } else {
                cmp_nav_plan_clear(e);
                cmp_nav_intent_clear(e);
            }
            break;

        case AI_STATE_ENGAGED:
            /* Task-driven hold: thief steal beat (shake / pause / grab) keeps ENGAGED
             * for sight continuity but must not chase — same layering idea as
             * task_locks_investigating for drone tasks above.
             * Drone SPOT uses the same hold to freeze in place during its detection pause. */
            if ((ecs_mask[idx] & CMP_MASK(CMP_AI_TASK)) != 0 &&
                (cmp_ai_task[idx].type == AI_TASK_THIEF_STEAL ||
                 cmp_ai_task[idx].type == AI_TASK_DRONE_SPOT)) {
                cmp_nav_plan_clear(e);
                cmp_nav_intent_clear(e);
                if ((ecs_mask[idx] & CMP_MASK(CMP_VEL)) != 0) {
                    cmp_vel[idx].x = 0.0f;
                    cmp_vel[idx].y = 0.0f;
                }
                break;
            }
            if (!facts->target_valid) {
                cmp_nav_plan_clear(e);
                cmp_nav_intent_clear(e);
                break;
            }
            ai_plan_nav_location(e, current_room, &facts->target, chase_rule);
            break;

        case AI_STATE_RETURNING: {
            cmp_nav_plan_t* plan = &cmp_nav_plan[idx];
            location_point_t home_goal = location_point_room(ai->home_room, ai->home_x, ai->home_y);
            ai_plan_nav_location(e, current_room, &home_goal, NAV_GOAL_EXACT_POINT);
            if (ai_home_point_reached(idx, ai, plan, nav)) {
                cmp_nav_plan_clear(e);
                cmp_nav_intent_clear(e);
                ai_fsm_transition(idx, ai, facts, AI_STATE_PATROL);
            }
            break;
        }

        default:
            cmp_nav_plan_clear(e);
            cmp_nav_intent_clear(e);
            break;
    }
}

void sys_ai_fsm_tick(float dt)
{
    for (int idx = 0; idx < ECS_MAX_ENTITIES; ++idx) {
        if (!ecs_alive_idx(idx)) continue;
        const ComponentMask req = CMP_MASK(CMP_AI_STATE) | CMP_MASK(CMP_AI_FACTS)
                                | CMP_MASK(CMP_NAV_PLAN) | CMP_MASK(CMP_NAV_INTENT)
                                | CMP_MASK(CMP_POS);
        if ((ecs_mask[idx] & req) != req) continue;
        if (ecs_empable_is_disabled_idx(idx)) continue;

        cmp_ai_state_t* ai    = &cmp_ai_state[idx];
        cmp_ai_facts_t* facts = &cmp_ai_facts[idx];
        const cmp_ai_patrol_t* patrol =
            ((ecs_mask[idx] & CMP_MASK(CMP_AI_PATROL)) != 0) ? &cmp_ai_patrol[idx] : NULL;

        if (!ai->home_initialized) {
            ai->home_x = cmp_pos[idx].x;
            ai->home_y = cmp_pos[idx].y;
            {
                room_id_t hr = ROOM_ID_INVALID;
                world_areas_point_kind_t hk =
                    world_areas_room_at_point(ai->home_x, ai->home_y, &hr);
                if (hk == WORLD_AREAS_POINT_IN_ROOM)
                    ai->home_room = (int)hr;
                else
                    ai->home_room = -1;
            }
            if (ai->home_room < 0) {
                const area_door_t* hd = world_areas_door_at_point(ai->home_x, ai->home_y);
                if (hd)
                    ai->home_room = hd->room_a;
            }
            ai->home_initialized = true;
        }

        int current_room = ai_entity_room_for_plan(
            cmp_pos[idx].x, cmp_pos[idx].y, &cmp_nav_plan[idx]);

        /* Defensive: repair a target that has world coords but no valid area yet. */
        if (facts->target_valid && !location_point_strategic_valid(&facts->target)
            && facts->target.has_position) {
            facts->target.area   = world_areas_location_at_point(facts->target.x, facts->target.y);
            facts->target_valid  = location_point_strategic_valid(&facts->target);
        }

        ai_fsm_update_transitions(idx, ai, facts, current_room, dt,
                                  &cmp_nav_intent[idx], &cmp_nav_plan[idx]);
        ai_fsm_update_goal(idx, current_room, dt, patrol, ai, facts);
    }
}

SYSTEMS_ADAPT_DT(sys_ai_fsm_tick_adapt, sys_ai_fsm_tick)
