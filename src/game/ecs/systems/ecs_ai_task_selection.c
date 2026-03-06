#include "game/ecs/ecs_game.h"
#include "game/navigation/location_point.h"
#include "game/ai/ai_debug.h"
#include "game/awareness_indicator/awareness_indicator.h"

#include "engine/ecs/ecs_core.h"
#include "engine/app/engine_scheduler/engine_scheduler.h"
#include "engine/world/world_areas.h"

/* Policy layer:
   - Reads role + current facts.
   - Chooses which task variant should be active this tick.
   - Does not write facts; perception owns live knowledge. */

ai_role_t ai_role_for_idx(int idx)
{
    if ((ecs_mask[idx] & CMP_MASK(CMP_AI_ROLE)) != 0) {
        return cmp_ai_role[idx].role;
    }
    return AI_ROLE_GUARD;
}

ai_task_type_t ai_default_task_for_role(ai_role_t role)
{
    return role == AI_ROLE_MECH ? AI_TASK_IDLE : AI_TASK_PATROL;
}

static ai_state_t ai_state_for_task(ai_task_type_t task)
{
    switch (task) {
        case AI_TASK_IDLE:
            return AI_STATE_IDLE;
        case AI_TASK_PATROL:
            return AI_STATE_PATROL;
        case AI_TASK_SUSPICIOUS:
            return AI_STATE_SUSPICIOUS;
        case AI_TASK_INVESTIGATE:
        case AI_TASK_DRONE_RADIO:
        case AI_TASK_DRONE_WAIT:
        case AI_TASK_DRONE_RETURN:
            return AI_STATE_INVESTIGATING;
        case AI_TASK_SEARCH:
            return AI_STATE_SEARCHING;
        case AI_TASK_RETURN_HOME:
            return AI_STATE_RETURNING;
        case AI_TASK_ENGAGE:
        case AI_TASK_THIEF_APPROACH:
        case AI_TASK_THIEF_STEAL:
        case AI_TASK_THIEF_HIDE:
        case AI_TASK_DRONE_SPOT:
            return AI_STATE_ENGAGED;
        default:
            return AI_STATE_IDLE;
    }
}

static void ai_task_set_basic_goal(cmp_ai_task_t* task, ai_task_type_t type,
                                   location_point_t goal)
{
    task->basic.type = type;
    task->basic.goal = goal;
    task->basic.goal_valid = location_point_strategic_valid(&goal);
}

static bool ai_room_center_point(int room_id, location_point_t* out)
{
    if (!out) return false;
    const world_areas_t* areas = world_areas_get();
    if (!areas) return false;
    for (int i = 0; i < areas->room_count; ++i) {
        const area_room_t* room = &areas->rooms[i];
        if (room->id != room_id) continue;
        float cx = room->bounds_x + room->bounds_w * 0.5f;
        float cy = room->bounds_y + room->bounds_h * 0.5f;
        *out = location_point_room(room_id, cx, cy);
        return location_point_strategic_valid(out);
    }
    return false;
}

void ai_apply_state_for_task(int idx, cmp_ai_state_t* ai, ai_task_type_t task)
{
    ai_state_t new_state = ai_state_for_task(task);
    if (ai->state == new_state) return;

#if DEBUG_BUILD
    AI_LOG(AI_LOG_TRANSITION,
           "[%d] %d -> %d via task=%d",
           idx, (int)ai->state, (int)new_state, (int)task);
#else
    (void)idx;
#endif

    ai->prev_state  = ai->state;
    ai->state       = new_state;
    ai->state_timer = 0.0f;

    if (new_state != AI_STATE_SEARCHING) {
        ai->search_goal_active = false;
        ai->search_point_index = 0;
    }
    if (new_state != AI_STATE_PATROL) {
        ai->patrol_goal_active = false;
        ai->patrol_pause_timer = 0.0f;
    }
}

void ai_task_switch(int idx, cmp_ai_task_t* task, cmp_ai_task_meta_t* meta,
                    cmp_ai_state_t* ai, ai_task_type_t next_task)
{
    if (task->type == next_task) {
        ai_apply_state_for_task(idx, ai, next_task);
        return;
    }

    /* The task component is a tagged union: switching type starts a fresh
       variant payload, while cmp_ai_state_t carries any controller memory that
       should survive the transition. */
    task->type = next_task;
    meta->status = AI_TASK_STATUS_IDLE;
    meta->next_task = AI_TASK_NONE;
    meta->next_task_valid = false;
    ai_apply_state_for_task(idx, ai, next_task);
}

static void ai_init_home_if_needed(int idx, cmp_ai_state_t* ai)
{
    if (ai->home_initialized) return;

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

static void ai_policy_consume_default_completion(int idx, cmp_ai_task_t* task,
                                                 cmp_ai_task_meta_t* meta,
                                                 cmp_ai_state_t* ai, const cmp_ai_facts_t* facts,
                                                 ai_role_t role)
{
    (void)facts;
    if (meta->status != AI_TASK_STATUS_COMPLETED) return;

    if (meta->next_task_valid) {
        ai_task_switch(idx, task, meta, ai, meta->next_task);
        return;
    }

    if (role == AI_ROLE_MECH) {
        switch (task->type) {
            case AI_TASK_INVESTIGATE:
            case AI_TASK_SEARCH:
                if (task->mech.mission_active && !task->mech.origin_room_visited) {
                    location_point_t origin_goal = task->mech.origin_report_loc;
                    if (task->mech.origin_room_id >= 0) {
                        (void)ai_room_center_point(task->mech.origin_room_id, &origin_goal);
                    }
                    ai_task_set_basic_goal(task, AI_TASK_INVESTIGATE, origin_goal);
                    ai_task_switch(idx, task, meta, ai, AI_TASK_INVESTIGATE);
                } else {
                    ai_task_switch(idx, task, meta, ai, AI_TASK_RETURN_HOME);
                }
                return;

            case AI_TASK_RETURN_HOME:
                task->mech.mission_active = false;
                task->mech.origin_room_visited = false;
                task->mech.origin_room_id = -1;
                task->mech.origin_report_loc = location_point_invalid();
                ai_task_switch(idx, task, meta, ai, AI_TASK_IDLE);
                return;

            default:
                break;
        }
    }

    switch (task->type) {
        case AI_TASK_SUSPICIOUS:
            if (task->basic.goal_valid) {
                ai_task_switch(idx, task, meta, ai, AI_TASK_INVESTIGATE);
            } else {
                ai_task_switch(idx, task, meta, ai, ai_default_task_for_role(role));
            }
            return;

        case AI_TASK_INVESTIGATE:
        case AI_TASK_SEARCH:
            ai_task_switch(idx, task, meta, ai, AI_TASK_RETURN_HOME);
            return;

        case AI_TASK_RETURN_HOME:
            ai_task_switch(idx, task, meta, ai, ai_default_task_for_role(role));
            return;

        case AI_TASK_IDLE:
        case AI_TASK_PATROL:
        case AI_TASK_ENGAGE:
        default:
            ai_task_switch(idx, task, meta, ai, ai_default_task_for_role(role));
            return;
    }
}

static bool ai_task_ignores_sound(ai_task_type_t type)
{
    switch (type) {
        case AI_TASK_THIEF_STEAL:
        case AI_TASK_THIEF_HIDE:
        case AI_TASK_DRONE_SPOT:
        case AI_TASK_DRONE_RADIO:
        case AI_TASK_DRONE_WAIT:
        case AI_TASK_DRONE_RETURN:
            return true;
        default:
            return false;
    }
}

static ecs_entity_t ai_find_tardas_near(const location_point_t* loc)
{
    if (!loc || !loc->has_position) return ecs_null();
    const float k_tardas_lock_radius_px = 24.0f;
    const float k_r2 = k_tardas_lock_radius_px * k_tardas_lock_radius_px;

    for (int i = 0; i < ECS_MAX_ENTITIES; ++i) {
        if (!ecs_alive_idx(i)) continue;
        const ComponentMask req = CMP_MASK(CMP_TARDAS) | CMP_MASK(CMP_POS);
        if ((ecs_mask[i] & req) != req) continue;
        float dx = cmp_pos[i].x - loc->x;
        float dy = cmp_pos[i].y - loc->y;
        if (dx * dx + dy * dy <= k_r2) {
            return handle_from_index(i);
        }
    }
    return ecs_null();
}

static void ai_mech_start_report_mission(cmp_ai_task_t* task, const location_point_t* report_loc)
{
    if (!task || !report_loc || !location_point_strategic_valid(report_loc)) return;
    ai_task_set_basic_goal(task, AI_TASK_INVESTIGATE, *report_loc);
    task->mech.mission_active = true;
    task->mech.origin_report_loc = *report_loc;
    task->mech.origin_room_id = (int)location_area_room_for_graph(&report_loc->area);
    task->mech.origin_room_visited = false;
}

static void ai_mech_update_origin_progress(int idx, cmp_ai_task_t* task)
{
    if (!task || !task->mech.mission_active || task->mech.origin_room_visited) return;
    if (task->type != AI_TASK_INVESTIGATE && task->type != AI_TASK_SEARCH) return;
    if ((ecs_mask[idx] & CMP_MASK(CMP_POS)) == 0) return;

    room_id_t rid = ROOM_ID_INVALID;
    world_areas_point_kind_t kind = world_areas_room_at_point(cmp_pos[idx].x, cmp_pos[idx].y, &rid);
    if (kind == WORLD_AREAS_POINT_IN_ROOM && (int)rid == task->mech.origin_room_id) {
        task->mech.origin_room_visited = true;
    }
}

static void ai_policy_tick(int idx, cmp_ai_task_t* task, cmp_ai_task_meta_t* meta,
                           cmp_ai_state_t* ai, const cmp_ai_facts_t* facts)
{
    ai_role_t role = ai_role_for_idx(idx);

    if (task->type == AI_TASK_NONE) {
        ai_task_switch(idx, task, meta, ai, ai_default_task_for_role(role));
    }

    ai_policy_consume_default_completion(idx, task, meta, ai, facts, role);

    if (role == AI_ROLE_MECH) {
        ai_mech_update_origin_progress(idx, task);

        if (facts->report.reported_now && location_point_strategic_valid(&facts->report.report_loc)) {
            if (!task->mech.mission_active) {
                ai_mech_start_report_mission(task, &facts->report.report_loc);
            } else {
                ai_task_set_basic_goal(task, AI_TASK_INVESTIGATE, facts->report.report_loc);
            }
            awareness_indicator_push_mech_report(handle_from_index(idx));
            ai_task_switch(idx, task, meta, ai, AI_TASK_INVESTIGATE);
            return;
        }

        if (task->type == AI_TASK_IDLE) {
            return; /* asleep: ignore hearing/sight until report arrives */
        }

        if ((task->type == AI_TASK_INVESTIGATE || task->type == AI_TASK_SEARCH || task->type == AI_TASK_RETURN_HOME)
            && facts->sight.visible_now
            && facts->sight.visible_target_loc.has_position) {
            /* Facts are re-evaluated every tick, so reacquiring sight cleanly
               interrupts investigate/search/return and re-enters engage. */
            ai_task_set_basic_goal(task, AI_TASK_ENGAGE, facts->sight.visible_target_loc);
            ai_task_switch(idx, task, meta, ai, AI_TASK_ENGAGE);
            return;
        }

        if ((task->type == AI_TASK_INVESTIGATE || task->type == AI_TASK_SEARCH || task->type == AI_TASK_RETURN_HOME)
            && facts->hearing.heard_now
            && location_point_strategic_valid(&facts->hearing.heard_loc)) {
            ai_task_set_basic_goal(task, AI_TASK_INVESTIGATE, facts->hearing.heard_loc);
            ai_task_switch(idx, task, meta, ai, AI_TASK_INVESTIGATE);
            return;
        }

        return;
    }

    if (facts->hearing.heard_now
        && !ai_task_ignores_sound(task->type)
        && ai->state != AI_STATE_ENGAGED
        && location_point_strategic_valid(&facts->hearing.heard_loc)) {
        ai_task_set_basic_goal(task, AI_TASK_INVESTIGATE, facts->hearing.heard_loc);
        ai_task_switch(idx, task, meta, ai, AI_TASK_INVESTIGATE);
        return;
    }

    if (role == AI_ROLE_THIEF
        && task->type != AI_TASK_THIEF_APPROACH
        && task->type != AI_TASK_THIEF_STEAL
        && task->type != AI_TASK_THIEF_HIDE
        && facts->sight.visible_now) {
        ecs_entity_t seen_tardas = ai_find_tardas_near(&facts->sight.visible_target_loc);
        if (ent_index_checked(seen_tardas) >= 0) {
            task->thief.type = AI_TASK_THIEF_APPROACH;
            task->thief.target = seen_tardas;
            meta->status = AI_TASK_STATUS_IDLE;
            ai_apply_state_for_task(idx, ai, AI_TASK_THIEF_APPROACH);
            return;
        }
    }

    if (role == AI_ROLE_DRONE && task->type == AI_TASK_PATROL && facts->sight.visible_now) {
        ai_task_drone_t* drone = &task->drone;
        if (drone->report_cooldown_sec <= 0.0f && !drone->report_latched) {
            drone->type = AI_TASK_DRONE_SPOT;
            drone->sighted = ecs_null();
            drone->sighted_loc = facts->sight.visible_target_loc;
            drone->report_latched = true;
            drone->spot_timer_sec = 0.0f;
            meta->status = AI_TASK_STATUS_IDLE;
            ai_apply_state_for_task(idx, ai, AI_TASK_DRONE_SPOT);
            return;
        }
    }

    if (role != AI_ROLE_THIEF && role != AI_ROLE_DRONE && facts->sight.visible_now) {
        if (task->type != AI_TASK_ENGAGE) {
            ai_task_switch(idx, task, meta, ai, AI_TASK_ENGAGE);
            return;
        }
    }
}

static void sys_ai_base_forward_reports(void)
{
    for (int bidx = 0; bidx < ECS_MAX_ENTITIES; ++bidx) {
        if (!ecs_alive_idx(bidx)) continue;
        const ComponentMask req = CMP_MASK(CMP_AI_BASE) | CMP_MASK(CMP_PERCEPTION_INBOX);
        if ((ecs_mask[bidx] & req) != req) continue;

        perception_event_t ev;
        while (cmp_perception_inbox_pop(bidx, &ev)) {
            if (ev.type != PERCEPT_EVENT_ALLY_REPORT) continue;

            const ComponentMask mech_req = CMP_MASK(CMP_AI_STATE) | CMP_MASK(CMP_AI_ROLE)
                                         | CMP_MASK(CMP_PERCEPTION_INBOX) | CMP_MASK(CMP_POS);
            int mech_idx = ent_index_checked(cmp_ai_base[bidx].mech_handle);
            if (mech_idx < 0 || !ecs_alive_idx(mech_idx)
                || (ecs_mask[mech_idx] & mech_req) != mech_req) {
                continue;
            }
            if (cmp_ai_role[mech_idx].role != AI_ROLE_MECH) {
                continue;
            }

            (void)cmp_perception_inbox_push(mech_idx, &ev);
        }
    }
}

static bool ai_task_entity_ready(int idx)
{
    if (!ecs_alive_idx(idx)) return false;
    const ComponentMask req = CMP_MASK(CMP_AI_TASK) | CMP_MASK(CMP_AI_STATE)
                            | CMP_MASK(CMP_AI_FACTS) | CMP_MASK(CMP_AI_TASK_META)
                            | CMP_MASK(CMP_POS) | CMP_MASK(CMP_NAV_PLAN)
                            | CMP_MASK(CMP_NAV_INTENT);
    if ((ecs_mask[idx] & req) != req) return false;
    if (ecs_empable_is_disabled_idx(idx)) return false;
    return true;
}

void sys_ai_task_selection(float dt)
{
    (void)dt;

    for (int idx = 0; idx < ECS_MAX_ENTITIES; ++idx) {
        if (!ai_task_entity_ready(idx)) continue;

        cmp_ai_task_t* task = &cmp_ai_task[idx];
        cmp_ai_task_meta_t* meta = &cmp_ai_task_meta[idx];
        cmp_ai_state_t* ai = &cmp_ai_state[idx];
        const cmp_ai_facts_t* facts = &cmp_ai_facts[idx];

        ai_init_home_if_needed(idx, ai);

        /* Read the latest fact snapshot and decide which task should own
           execution this tick. */
        ai_policy_tick(idx, task, meta, ai, facts);
        ai_apply_state_for_task(idx, ai, task->type);
    }

    sys_ai_base_forward_reports();
}

SYSTEMS_ADAPT_DT(sys_ai_task_selection_adapt, sys_ai_task_selection)
