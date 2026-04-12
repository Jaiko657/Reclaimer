#include "game/ecs/ecs_game.h"
#include "game/ecs/systems/ecs_ai_task_internal.h"
#include "game/services/navigation/location_point.h"

#include "engine/app/engine_scheduler/engine_scheduler.h"
#include "engine/ecs/core/ecs_core.h"
#include "engine/services/room_graph/room_graph.h"
#include "engine/world/world_areas.h"

#include <math.h>

/* Drone-only execution layer:
   - Runs the current task.
   - Updates only task-local payload, nav, and visual/controller outputs.
   - Never mutates cmp_ai_facts_t and never changes task->type. All task
     transitions are owned by sys_ai_task_selection. */

static uint32_t ai_rand_next(role_global_t* ai)
{
    ai->rng_state = ai->rng_state * 1664525u + 1013904223u;
    return ai->rng_state;
}

static float ai_rand_unit(role_global_t* ai)
{
    return (float)(ai_rand_next(ai) & 0x00ffffffu) / 16777215.0f;
}

static int ai_entity_room_for_plan(float px, float py, const cmp_nav_plan_t* plan)
{
    room_id_t rid = ROOM_ID_INVALID;
    world_areas_point_kind_t k = world_areas_room_at_point(px, py, &rid);
    if (k == WORLD_AREAS_POINT_IN_ROOM)
        return (int)rid;

    const area_door_t* door = world_areas_door_at_point(px, py);
    if (door) {
        if (plan && plan->route_valid && plan->strategic_step_index < plan->strategic_route.count) {
            int step_room = plan->strategic_route.steps[plan->strategic_step_index].room_id;
            if (step_room == door->room_a || step_room == door->room_b)
                return step_room;
        }
        return door->room_a;
    }
    return -1;
}

static bool ai_patrol_point_reached(int idx, int goal_room, float goal_x, float goal_y,
                                    const cmp_nav_plan_t* plan)
{
    if (!plan || !plan->route_valid || plan->strategic_route.count <= 0)
        return false;
    if (plan->strategic_step_index < plan->strategic_route.count - 1)
        return false;
    if (world_areas_door_at_point(cmp_pos[idx].x, cmp_pos[idx].y) != NULL)
        return false;

    int firm_room = ai_entity_room_for_plan(cmp_pos[idx].x, cmp_pos[idx].y, plan);
    if (firm_room >= 0 && firm_room != goal_room)
        return false;

    float dx = cmp_pos[idx].x - goal_x;
    float dy = cmp_pos[idx].y - goal_y;
    return dx * dx + dy * dy <= 1.0f;
}

static float ai_patrol_pause_duration(const cmp_ai_patrol_t* patrol, role_global_t* ai)
{
    if (patrol->patrol_pause_max_sec <= patrol->patrol_pause_min_sec) {
        return patrol->patrol_pause_min_sec;
    }
    const float t = ai_rand_unit(ai);
    return patrol->patrol_pause_min_sec
         + (patrol->patrol_pause_max_sec - patrol->patrol_pause_min_sec) * t;
}

static bool ai_choose_patrol_room(int current_room, const cmp_ai_patrol_t* patrol,
                                  role_global_t* ai, const ai_task_patrol_t* task_patrol,
                                  int* out_room)
{
    if (!room_graph_ready() || !out_room) return false;

    int candidates[ROOM_GRAPH_MAX_ROOMS];
    int candidate_count = 0;

    if (patrol->patrol_hops == 0) {
        int home_room = (int)location_area_room_for_graph(&ai->home.area);
        if (home_room < 0) return false;
        candidates[candidate_count++] = home_room;
    } else if (patrol->patrol_hops < 0) {
        const int count = room_graph_node_count();
        for (int i = 0; i < count && candidate_count < ROOM_GRAPH_MAX_ROOMS; ++i) {
            int room_id = -1;
            room_graph_node_info(i, &room_id, NULL, NULL);
            if (room_id >= 0) candidates[candidate_count++] = room_id;
        }
    } else {
        room_graph_room_list_t rooms = {0};
        int home_room = (int)location_area_room_for_graph(&ai->home.area);
        if (home_room < 0 || !room_graph_get_rooms_within_distance(home_room, patrol->patrol_hops, &rooms)) {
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
        if (candidate_count > 2 && task_patrol && room_id == task_patrol->prev_room) continue;
        filtered[filtered_count++] = room_id;
    }

    if (filtered_count == 0) {
        for (int i = 0; i < candidate_count; ++i)
            filtered[filtered_count++] = candidates[i];
    }

    *out_room = filtered[(int)(ai_rand_next(ai) % (uint32_t)filtered_count)];
    return true;
}

static void ai_choose_patrol_goal(int idx, int current_room, const cmp_ai_patrol_t* patrol,
                                  role_global_t* ai, ai_task_patrol_t* task_patrol)
{
    int patrol_room = -1;
    if (!ai_choose_patrol_room(current_room, patrol, ai, task_patrol, &patrol_room)) return;

    float patrol_x = cmp_pos[idx].x;
    float patrol_y = cmp_pos[idx].y;
    if (!world_areas_room_center((room_id_t)patrol_room, &patrol_x, &patrol_y)) {
        if (!world_areas_room_random_point((room_id_t)patrol_room, &ai->rng_state, 24.0f, &patrol_x, &patrol_y)) return;
    }

    task_patrol->goal_room   = patrol_room;
    task_patrol->goal_x      = patrol_x;
    task_patrol->goal_y      = patrol_y;
    task_patrol->goal_active = true;
    task_patrol->search_active = false;
}

#define AI_PATROL_NAV_FAIL_GIVE_UP 10
#define AI_PATROL_ROOM_SEARCH_INSET 24.0f

static void ai_patrol_clear_search(ai_task_patrol_t* task_patrol)
{
    if (!task_patrol) return;
    task_patrol->search_active = false;
    task_patrol->search_x = 0.0f;
    task_patrol->search_y = 0.0f;
}

static bool ai_patrol_choose_search_point(room_id_t room_id, role_global_t* ai,
                                          ai_task_patrol_t* task_patrol)
{
    if (!ai || !task_patrol || room_id < 0) return false;

    float x = 0.0f;
    float y = 0.0f;
    if (!world_areas_room_random_point(room_id, &ai->rng_state, AI_PATROL_ROOM_SEARCH_INSET, &x, &y)) {
        return false;
    }

    task_patrol->search_x = x;
    task_patrol->search_y = y;
    task_patrol->search_active = true;
    return true;
}

static void ai_patrol_search_room_tick(int idx, ecs_entity_t e, role_global_t* ai,
                                       ai_task_patrol_t* task_patrol,
                                       room_id_t search_room)
{
    cmp_nav_intent_t* nav = &cmp_nav_intent[idx];

    if (search_room < 0) {
        ai_patrol_clear_search(task_patrol);
        cmp_nav_plan_clear(e);
        cmp_nav_intent_clear(e);
        return;
    }

    if (task_patrol->search_active) {
        nav->stuck_timeout_sec   = 3.5f;
        nav->repath_cooldown_sec = 0.4f;
    }

    if (task_patrol->search_active &&
        ai_patrol_point_reached(idx, search_room, task_patrol->search_x,
                                task_patrol->search_y, &cmp_nav_plan[idx])) {
        ai_patrol_clear_search(task_patrol);
        cmp_nav_plan_clear(e);
        cmp_nav_intent_clear(e);
        return;
    }

    if (task_patrol->search_active && nav->status == NAV_INTENT_FAILED) {
        if (nav->fail_count >= AI_PATROL_NAV_FAIL_GIVE_UP) {
            ai_patrol_clear_search(task_patrol);
            cmp_nav_plan_clear(e);
            cmp_nav_intent_clear(e);
            return;
        }
        nav->status = NAV_INTENT_PENDING;
        nav_path_reset(&nav->path);
        return;
    }

    if (!task_patrol->search_active &&
        !ai_patrol_choose_search_point(search_room, ai, task_patrol)) {
        cmp_nav_plan_clear(e);
        cmp_nav_intent_clear(e);
        return;
    }

    cmp_nav_plan_set_goal_with_rule(
        e,
        location_point_room(search_room, task_patrol->search_x, task_patrol->search_y),
        NAV_GOAL_REACHABLE_NEAR_POINT);
}

void ai_task_patrol_tick(int idx, ecs_entity_t e, role_global_t* ai,
                         const cmp_ai_patrol_t* patrol,
                         float dt)
{
    cmp_nav_intent_t* nav = &cmp_nav_intent[idx];
    ai_task_patrol_t* task_patrol = &cmp_ai_task[idx].patrol;

    if (!patrol) {
        cmp_nav_plan_clear(e);
        cmp_nav_intent_clear(e);
        return;
    }

    int current_room = ai_entity_room_for_plan(cmp_pos[idx].x, cmp_pos[idx].y, &cmp_nav_plan[idx]);

    if (task_patrol->pause_timer > 0.0f) {
        task_patrol->pause_timer -= dt;
        if (task_patrol->pause_timer < 0.0f) task_patrol->pause_timer = 0.0f;
        if (task_patrol->pause_timer <= 0.0f) {
            ai_patrol_clear_search(task_patrol);
            cmp_nav_plan_clear(e);
            cmp_nav_intent_clear(e);
            return;
        }
        ai_patrol_search_room_tick(idx, e, ai, task_patrol, task_patrol->prev_room);
        return;
    }

    if (task_patrol->goal_active) {
        nav->stuck_timeout_sec   = 3.5f;
        nav->repath_cooldown_sec = 0.4f;
    }

    if (task_patrol->goal_active &&
        ai_patrol_point_reached(idx, task_patrol->goal_room, task_patrol->goal_x,
                                task_patrol->goal_y, &cmp_nav_plan[idx])) {
        task_patrol->prev_room   = task_patrol->goal_room;
        task_patrol->goal_active = false;
        task_patrol->pause_timer = ai_patrol_pause_duration(patrol, ai);
        ai_patrol_clear_search(task_patrol);
        cmp_nav_plan_clear(e);
        cmp_nav_intent_clear(e);
        return;
    }

    if (task_patrol->goal_active && nav->status == NAV_INTENT_FAILED) {
        if (nav->fail_count >= AI_PATROL_NAV_FAIL_GIVE_UP) {
            task_patrol->prev_room   = task_patrol->goal_room;
            task_patrol->goal_active = false;
            task_patrol->pause_timer = ai_patrol_pause_duration(patrol, ai);
            ai_patrol_clear_search(task_patrol);
            cmp_nav_plan_clear(e);
            cmp_nav_intent_clear(e);
            return;
        }
        nav->status = NAV_INTENT_PENDING;
        nav_path_reset(&nav->path);
        return;
    }

    if (!task_patrol->goal_active) {
        ai_choose_patrol_goal(idx, current_room, patrol, ai, task_patrol);
    }

    if (task_patrol->goal_active) {
        cmp_nav_plan_set_goal_with_rule(
            e,
            location_point_room(task_patrol->goal_room, task_patrol->goal_x, task_patrol->goal_y),
            NAV_GOAL_REACHABLE_NEAR_POINT);
    } else {
        cmp_nav_plan_clear(e);
        cmp_nav_intent_clear(e);
    }
}


void sys_ai_task_execution(float dt)
{
    for (int idx = 0; idx < ECS_MAX_ENTITIES; ++idx) {
        if (!ai_task_entity_ready(idx)) continue;

        ai_apply_state_for_task(idx, &cmp_role[idx].global, cmp_ai_task[idx].type);

        switch (cmp_role[idx].role) {
            case ROLE_DRONE:
                ai_task_execution_drone_tick(idx, dt);
                break;
            case ROLE_THIEF:
                ai_task_execution_thief_tick(idx, dt);
                break;
            case ROLE_MECH:
                ai_task_execution_mech_tick(idx, dt);
                break;
            case ROLE_GUARD:
                ai_task_execution_guard_tick(idx, dt);
                break;
            default:
                break;
        }
    }
}

SYSTEMS_ADAPT_DT(sys_ai_task_execution_adapt, sys_ai_task_execution)
