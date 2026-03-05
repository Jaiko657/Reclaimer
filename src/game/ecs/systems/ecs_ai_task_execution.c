#include "game/ecs/ecs_game.h"
#include "game/ecs/helpers/ecs_resource_helpers.h"
#include "game/ecs/helpers/ecs_storage_helpers.h"
#include "game/navigation/location_point.h"
#include "game/ai/ai_debug.h"

#include "engine/ecs/ecs_core.h"
#include "engine/app/engine_scheduler/engine_scheduler.h"
#include "engine/prefab/loading/pf_loading.h"
#include "engine/services/effects/effects.h"
#include "engine/services/effects/fx_anim_library.h"
#include "game/game_fx_ids.h"
#include "engine/services/room_graph/room_graph.h"
#include "engine/world/world_areas.h"

#include "game/ecs/systems/ecs_ai_task_internal.h"

#include <math.h>

/* Policy helpers */

#if DEBUG_BUILD
static const char* policy_action_str(task_policy_action_t action)
{
    return action == TASK_POLICY_DROP ? "DROP" : "DEFER";
}
#endif

static void task_set_policy(int idx, perception_event_mask_t blocked,
                            task_policy_action_t action)
{
    const ai_task_policy_t prev = cmp_ai_task_meta[idx].policy;

    if (prev.active && prev.blocked_mask == blocked && prev.blocked_action == action) {
        return;
    }

    cmp_ai_task_meta[idx].policy = (ai_task_policy_t){
        .blocked_mask   = blocked,
        .blocked_action = action,
        .active         = true,
    };

    if (prev.active) {
        AI_LOG(AI_LOG_POLICY,
               "[%d] policy updated (blocked=0x%x/%s -> 0x%x/%s)",
               idx,
               (unsigned)prev.blocked_mask, policy_action_str(prev.blocked_action),
               (unsigned)blocked, policy_action_str(action));
    } else {
        AI_LOG(AI_LOG_POLICY, "[%d] policy set (blocked=0x%x action=%s)",
               idx, (unsigned)blocked, policy_action_str(action));
    }
}

static void task_clear_policy(int idx)
{
    const ai_task_policy_t prev = cmp_ai_task_meta[idx].policy;
    if (!prev.active) return;

    cmp_ai_task_meta[idx].policy.active = false;
    AI_LOG(AI_LOG_POLICY, "[%d] policy cleared (was blocked=0x%x action=%s)",
           idx, (unsigned)prev.blocked_mask, policy_action_str(prev.blocked_action));
}

static void ai_task_complete(cmp_ai_task_meta_t* meta)
{
    meta->status = AI_TASK_STATUS_COMPLETED;
    meta->next_task = AI_TASK_NONE;
    meta->next_task_valid = false;
}

static void ai_task_complete_to(cmp_ai_task_meta_t* meta, ai_task_type_t next_task)
{
    meta->status = AI_TASK_STATUS_COMPLETED;
    meta->next_task = next_task;
    meta->next_task_valid = true;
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
            world_areas_point_kind_t k = world_areas_room_at_point(*out_x, *out_y, &r);
            if (!(k == WORLD_AREAS_POINT_IN_ROOM && (int)r == room_id)) return false;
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
            if (!(k == WORLD_AREAS_POINT_IN_ROOM && (int)r == room_id)) continue;
        }
        *out_x = x;
        *out_y = y;
        return true;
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
        if (plan && plan->route_valid && plan->strategic_step_index < plan->strategic_route.count) {
            int step_room = plan->strategic_route.steps[plan->strategic_step_index].room_id;
            if (step_room == door->room_a || step_room == door->room_b)
                return step_room;
        }
        return door->room_a;
    }
    return -1;
}

static void ai_plan_nav_location(ecs_entity_t e, const location_point_t* loc, nav_goal_rule_t rule)
{
    if (!loc || !location_point_strategic_valid(loc)) {
        cmp_nav_plan_clear(e);
        cmp_nav_intent_clear(e);
        return;
    }
    cmp_nav_plan_set_goal_with_rule(e, *loc, rule);
}

static bool ai_patrol_point_reached(int idx, int goal_room, float goal_x, float goal_y,
                                    const cmp_nav_plan_t* plan)
{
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

    float dx = px - goal_x;
    float dy = py - goal_y;
    return dx * dx + dy * dy <= 1.0f;
}

static bool ai_investigation_point_reached(int idx, const cmp_ai_facts_t* facts,
                                           const cmp_nav_plan_t* plan)
{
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

    float dx = px - gx;
    float dy = py - gy;
    return dx * dx + dy * dy <= 1.0f;
}

static bool ai_home_point_reached(int idx, const cmp_ai_state_t* ai,
                                  const cmp_nav_plan_t* plan)
{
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

    float dx = px - ai->home_x;
    float dy = py - ai->home_y;
    return dx * dx + dy * dy <= 1.0f;
}

static float ai_patrol_pause_duration(const cmp_ai_patrol_t* patrol, cmp_ai_state_t* ai)
{
    if (patrol->patrol_pause_max_sec <= patrol->patrol_pause_min_sec) {
        return patrol->patrol_pause_min_sec;
    }
    const float t = ai_rand_unit(ai);
    return patrol->patrol_pause_min_sec
         + (patrol->patrol_pause_max_sec - patrol->patrol_pause_min_sec) * t;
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
        for (int i = 0; i < candidate_count; ++i)
            filtered[filtered_count++] = candidates[i];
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

/* Resource/thief helpers */

static ecs_entity_t spawn_resource_prefab(resource_type_t type, float x, float y)
{
    const char* path =
        (type == RESOURCE_TYPE_METAL) ? "assets/prefabs/metal.ent" : "assets/prefabs/plastic.ent";
    ecs_entity_t spawned = pf_spawn_entity_from_path(path, NULL);
    int spawned_idx = ent_index_checked(spawned);
    if (spawned_idx < 0) return ecs_null();
    cmp_add_position(spawned, x, y);
    return spawned;
}

static void emit_thief_drop_impact(ecs_entity_t dropped)
{
    int idx = ent_index_checked(dropped);
    if (idx < 0) return;
    if ((ecs_mask[idx] & CMP_MASK(CMP_POS)) == 0) return;

    float mass = 1.0f;
    if ((ecs_mask[idx] & CMP_MASK(CMP_PHYS_BODY)) != 0) {
        mass = cmp_phys_body[idx].mass;
        if (mass < 0.0f) mass = 0.0f;
    }

    const float hops_per_mass = 0.35f;
    const int hops_max = 4;
    int noise_hops = 1 + (int)(mass * hops_per_mass);
    if (noise_hops < 0) noise_hops = 0;
    if (noise_hops > hops_max) noise_hops = hops_max;

    gfx_vec2 feet = { .x = cmp_pos[idx].x, .y = cmp_pos[idx].y };
    (void)ecs_get_feet_position(dropped, &feet);
    location_area_t area = world_areas_location_at_point(feet.x, feet.y);
    ai_hearing_emit_noise(feet.x, feet.y, area, noise_hops);
    (void)fx_anim_library_spawn(GAME_FX_DROP_DUST, feet);
}

static void facing_to_vector(facing_t dir, float* out_x, float* out_y)
{
    static const float k = 0.70710678118f;
    static const gfx_vec2 dirs[] = {
        [DIR_NORTH]     = { 0.0f, -1.0f },
        [DIR_NORTHEAST] = { k,    -k    },
        [DIR_EAST]      = { 1.0f,  0.0f },
        [DIR_SOUTHEAST] = { k,     k    },
        [DIR_SOUTH]     = { 0.0f,  1.0f },
        [DIR_SOUTHWEST] = { -k,    k    },
        [DIR_WEST]      = { -1.0f, 0.0f },
        [DIR_NORTHWEST] = { -k,   -k    },
    };
    int i = (int)dir;
    if (i < 0 || i >= (int)(sizeof(dirs) / sizeof(dirs[0]))) {
        *out_x = 0.0f;
        *out_y = 1.0f;
        return;
    }
    *out_x = dirs[i].x;
    *out_y = dirs[i].y;
}

static bool thief_turned_away_from_tardas(int idx, int tardas_idx)
{
    if (tardas_idx < 0 || !ecs_alive_idx(tardas_idx) ||
        (ecs_mask[tardas_idx] & CMP_MASK(CMP_POS)) == 0) {
        return true;
    }

    float dx = cmp_pos[idx].x - cmp_pos[tardas_idx].x;
    float dy = cmp_pos[idx].y - cmp_pos[tardas_idx].y;
    float len2 = dx * dx + dy * dy;
    const float min_sep2 = 3.0f * 3.0f;
    if (len2 < min_sep2) return false;

    float invl = 1.0f / sqrtf(len2);
    float ax = dx * invl;
    float ay = dy * invl;

    const float k_face_dot = 0.38f;
    if ((ecs_mask[idx] & CMP_MASK(CMP_VEL)) == 0) return false;

    float fx = 0.0f, fy = 1.0f;
    facing_to_vector(cmp_vel[idx].facing.facingDir, &fx, &fy);
    if (fx * ax + fy * ay > k_face_dot) return true;

    float vx = cmp_vel[idx].x;
    float vy = cmp_vel[idx].y;
    float v2 = vx * vx + vy * vy;
    if (v2 > 4.0f) {
        float invv = 1.0f / sqrtf(v2);
        float vxu = vx * invv;
        float vyu = vy * invv;
        if (vxu * ax + vyu * ay > 0.32f) return true;
    }

    return false;
}

/* Shared execution */

static void ai_task_idle_tick(ecs_entity_t e)
{
    cmp_nav_plan_clear(e);
    cmp_nav_intent_clear(e);
}

static void ai_task_patrol_tick(int idx, ecs_entity_t e, cmp_ai_state_t* ai,
                                cmp_ai_task_meta_t* meta, const cmp_ai_patrol_t* patrol,
                                float dt)
{
    cmp_nav_intent_t* nav = &cmp_nav_intent[idx];
    meta->status = AI_TASK_STATUS_RUNNING;
    task_clear_policy(idx);

    if (!patrol) {
        cmp_nav_plan_clear(e);
        cmp_nav_intent_clear(e);
        return;
    }

    int current_room = ai_entity_room_for_plan(cmp_pos[idx].x, cmp_pos[idx].y, &cmp_nav_plan[idx]);

    if (ai->patrol_pause_timer > 0.0f) {
        ai->patrol_pause_timer -= dt;
        if (ai->patrol_pause_timer < 0.0f) ai->patrol_pause_timer = 0.0f;
        cmp_nav_plan_clear(e);
        cmp_nav_intent_clear(e);
        return;
    }

    if (ai->patrol_goal_active) {
        nav->stuck_timeout_sec   = 3.5f;
        nav->repath_cooldown_sec = 0.4f;
    }

    if (ai->patrol_goal_active &&
        ai_patrol_point_reached(idx, ai->patrol_goal_room, ai->patrol_goal_x,
                                ai->patrol_goal_y, &cmp_nav_plan[idx])) {
        ai->patrol_prev_room   = ai->patrol_goal_room;
        ai->patrol_goal_active = false;
        ai->patrol_pause_timer = ai_patrol_pause_duration(patrol, ai);
        cmp_nav_plan_clear(e);
        cmp_nav_intent_clear(e);
        return;
    }

    if (ai->patrol_goal_active && nav->status == NAV_INTENT_FAILED) {
        if (nav->fail_count >= AI_PATROL_NAV_FAIL_GIVE_UP) {
            ai->patrol_prev_room   = ai->patrol_goal_room;
            ai->patrol_goal_active = false;
            ai->patrol_pause_timer = ai_patrol_pause_duration(patrol, ai);
            cmp_nav_plan_clear(e);
            cmp_nav_intent_clear(e);
            return;
        }
        nav->status = NAV_INTENT_PENDING;
        nav_path_reset(&nav->path);
        return;
    }

    if (!ai->patrol_goal_active) {
        ai_choose_patrol_goal(idx, current_room, patrol, ai);
    }

    if (ai->patrol_goal_active) {
        cmp_nav_plan_set_goal(e, location_point_room(
            ai->patrol_goal_room, ai->patrol_goal_x, ai->patrol_goal_y));
    } else {
        cmp_nav_plan_clear(e);
        cmp_nav_intent_clear(e);
    }
}

static void ai_task_suspicious_tick(ecs_entity_t e, cmp_ai_state_t* ai,
                                    cmp_ai_task_meta_t* meta)
{
    meta->status = AI_TASK_STATUS_RUNNING;
    cmp_nav_plan_clear(e);
    cmp_nav_intent_clear(e);
    if (ai->state_timer >= ai->suspicious_timeout) {
        ai_task_complete(meta);
    }
}

static void ai_task_investigate_tick(int idx, ecs_entity_t e, cmp_ai_state_t* ai,
                                     cmp_ai_facts_t* facts, cmp_ai_task_meta_t* meta)
{
    meta->status = AI_TASK_STATUS_RUNNING;
    task_clear_policy(idx);

    if (!facts->target_valid) {
        cmp_nav_plan_clear(e);
        cmp_nav_intent_clear(e);
        ai_task_complete(meta);
        return;
    }

    ai_plan_nav_location(e, &facts->target, NAV_GOAL_EXACT_POINT);

    if (cmp_nav_intent[idx].status == NAV_INTENT_FAILED && cmp_nav_intent[idx].fail_count >= 3) {
        ai_task_complete_to(meta, AI_TASK_SEARCH);
        return;
    }
    if (ai_investigation_point_reached(idx, facts, &cmp_nav_plan[idx])) {
        ai_task_complete_to(meta, AI_TASK_SEARCH);
        return;
    }
    if (ai->state_timer > ai->investigate_timeout) {
        ai_task_complete_to(meta, AI_TASK_SEARCH);
    }
}

static void ai_task_search_tick(int idx, ecs_entity_t e, cmp_ai_state_t* ai,
                                cmp_ai_facts_t* facts, cmp_ai_task_meta_t* meta)
{
    meta->status = AI_TASK_STATUS_RUNNING;
    task_clear_policy(idx);

    if (!facts->target_valid) {
        cmp_nav_plan_clear(e);
        cmp_nav_intent_clear(e);
        ai_task_complete(meta);
        return;
    }

    int current_room = ai_entity_room_for_plan(cmp_pos[idx].x, cmp_pos[idx].y, &cmp_nav_plan[idx]);
    if (!location_area_contains_graph_room(&facts->target.area, current_room)) {
        ai_plan_nav_location(e, &facts->target, NAV_GOAL_EXACT_POINT);
    } else {
        if (ai->search_goal_active &&
            (cmp_nav_intent[idx].status == NAV_INTENT_REACHED
             || cmp_nav_intent[idx].status == NAV_INTENT_FAILED)) {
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
    }

    if (ai->state_timer > ai->search_timeout) {
        ai_task_complete(meta);
    }
}

static void ai_task_engage_tick(int idx, ecs_entity_t e, cmp_ai_facts_t* facts,
                                cmp_ai_task_meta_t* meta)
{
    meta->status = AI_TASK_STATUS_RUNNING;
    task_clear_policy(idx);

    if (!facts->can_see_target) {
        ai_task_complete_to(meta, AI_TASK_SUSPICIOUS);
        return;
    }

    if (!facts->target_valid) {
        cmp_nav_plan_clear(e);
        cmp_nav_intent_clear(e);
        return;
    }

    ai_plan_nav_location(e, &facts->target, NAV_GOAL_EXACT_POINT);
}

static void ai_task_return_home_tick(int idx, ecs_entity_t e, cmp_ai_state_t* ai,
                                     cmp_ai_task_meta_t* meta)
{
    meta->status = AI_TASK_STATUS_RUNNING;
    task_clear_policy(idx);

    location_point_t home_goal = location_point_room(ai->home_room, ai->home_x, ai->home_y);
    ai_plan_nav_location(e, &home_goal, NAV_GOAL_EXACT_POINT);
    if (ai_home_point_reached(idx, ai, &cmp_nav_plan[idx])) {
        cmp_nav_plan_clear(e);
        cmp_nav_intent_clear(e);
        ai_task_complete(meta);
    }
}

/* Role-specific execution */

static void ai_task_thief_approach_tick(int idx, ecs_entity_t e, cmp_ai_facts_t* facts,
                                        cmp_ai_task_t* task, cmp_ai_task_meta_t* meta,
                                        cmp_ai_state_t* ai)
{
    ai_task_thief_t* tt = &task->thief;
    meta->status = AI_TASK_STATUS_RUNNING;
    task_clear_policy(idx);
    ai_apply_state_for_task(idx, ai, facts, AI_TASK_THIEF_APPROACH);

    int target_idx = ent_index_checked(tt->target);
    if (target_idx < 0 || !ecs_alive_idx(target_idx) || (ecs_mask[target_idx] & CMP_MASK(CMP_POS)) == 0) {
        tt->target = ecs_null();
        ai_task_switch(idx, task, meta, ai, facts, AI_TASK_PATROL);
        return;
    }

    float tx = cmp_pos[target_idx].x;
    float ty = cmp_pos[target_idx].y;
    facts->target = location_point_from_world(tx, ty);
    facts->target_valid = location_point_strategic_valid(&facts->target);
    ai_plan_nav_location(e, &facts->target, NAV_GOAL_EXACT_POINT);

    float dx = tx - cmp_pos[idx].x;
    float dy = ty - cmp_pos[idx].y;
    float self_hx = 0.0f, self_hy = 0.0f;
    float tgt_hx = 0.0f, tgt_hy = 0.0f;
    if ((ecs_mask[idx] & CMP_MASK(CMP_COL)) != 0) {
        self_hx = cmp_col[idx].hx;
        self_hy = cmp_col[idx].hy;
    }
    if ((ecs_mask[target_idx] & CMP_MASK(CMP_COL)) != 0) {
        tgt_hx = cmp_col[target_idx].hx;
        tgt_hy = cmp_col[target_idx].hy;
    }
    float gap_x = fabsf(dx) - (self_hx + tgt_hx);
    float gap_y = fabsf(dy) - (self_hy + tgt_hy);
    if (gap_x < 0.0f) gap_x = 0.0f;
    if (gap_y < 0.0f) gap_y = 0.0f;
    if (sqrtf(gap_x * gap_x + gap_y * gap_y) <= 4.0f) {
        tt->type = AI_TASK_THIEF_STEAL;
        tt->steal_timer_sec = 0.0f;
        tt->steal_shake_started = false;
        task_set_policy(idx, PERCEPT_MASK_ALL, TASK_POLICY_DROP);
        facts->can_see_target = false;
        facts->target_valid = false;
        cmp_nav_plan_clear(e);
        cmp_nav_intent_clear(e);
        ai_apply_state_for_task(idx, ai, facts, AI_TASK_THIEF_STEAL);
        meta->status = AI_TASK_STATUS_IDLE;
    }
}

static void ai_task_thief_steal_tick(int idx, cmp_ai_facts_t* facts,
                                     cmp_ai_task_t* task, cmp_ai_task_meta_t* meta)
{
    ai_task_thief_t* tt = &task->thief;
    const float k_thief_steal_shake_duration_sec = 0.50f;
    const float k_thief_steal_post_shake_pause_sec = 0.50f;
    const float k_thief_steal_grab_flee_sec =
        k_thief_steal_shake_duration_sec + k_thief_steal_post_shake_pause_sec;
    const float k_thief_steal_shake_amplitude_px = 1.35f;
    const float k_thief_steal_shake_frequency_hz = 22.0f;

    meta->status = AI_TASK_STATUS_RUNNING;
    task_set_policy(idx, PERCEPT_MASK_ALL, TASK_POLICY_DROP);
    facts->can_see_target = false;
    facts->target_valid = false;
    if ((ecs_mask[idx] & CMP_MASK(CMP_VEL)) != 0) {
        cmp_vel[idx].x = 0.0f;
        cmp_vel[idx].y = 0.0f;
    }

    if (!tt->steal_shake_started) {
        int target_idx = ent_index_checked(tt->target);
        if (target_idx >= 0 && ecs_alive_idx(target_idx) &&
            (ecs_mask[target_idx] & CMP_MASK(CMP_SPR)) != 0) {
            (void)fx_entity_shake_start(tt->target,
                                        k_thief_steal_shake_duration_sec,
                                        k_thief_steal_shake_amplitude_px,
                                        k_thief_steal_shake_frequency_hz);
        }
        tt->steal_shake_started = true;
    }

    tt->steal_timer_sec += 0.016f;
    if (tt->steal_timer_sec < k_thief_steal_grab_flee_sec) {
        return;
    }

    {
        ecs_entity_t tardas = tt->target;
        int tardas_idx = ent_index_checked(tardas);
        if (!(tardas_idx >= 0 && ecs_alive_idx(tardas_idx) &&
              (ecs_mask[tardas_idx] & CMP_MASK(CMP_STORAGE)))) {
            tardas = ecs_storage_find_tardas();
            tardas_idx = ent_index_checked(tardas);
        }

        bool stole = false;
        if (tardas_idx >= 0 && ecs_alive_idx(tardas_idx) &&
            (ecs_mask[tardas_idx] & CMP_MASK(CMP_STORAGE))) {
            resource_type_t stolen_type = RESOURCE_TYPE_PLASTIC;
            if (ecs_storage_take_random(tardas, &stolen_type)) {
                ecs_entity_t thief_e = handle_from_index(idx);
                if (ecs_storage_add_resource(thief_e, stolen_type, 1)) {
                    stole = true;
                    AI_LOG(AI_LOG_TASK, "[%d] task THIEF_STEAL stole %s from tardas",
                           idx, resource_type_to_string(stolen_type));
                }
            }
        }

        location_area_t source_area =
            world_areas_location_at_point(cmp_pos[idx].x, cmp_pos[idx].y);
        ai_hearing_emit_noise(cmp_pos[idx].x, cmp_pos[idx].y, source_area, 4);

        if (!stole) {
            AI_LOG(AI_LOG_TASK, "[%d] task THIEF_STEAL found no stealable tardas resource", idx);
        }
    }

    if (room_graph_ready()) {
        location_area_t ai_loc = world_areas_location_at_point(cmp_pos[idx].x, cmp_pos[idx].y);
        int ai_room = -1;
        if (ai_loc.type == LOCATION_AREA_TYPE_ROOM && ai_loc.room.room_id >= 0) {
            ai_room = (int)ai_loc.room.room_id;
        } else if (ai_loc.type == LOCATION_AREA_TYPE_DOOR) {
            ai_room = (int)ai_loc.door.room_a;
        }

        int dead_end_room = -1;
        if (ai_room >= 0) {
            room_graph_find_nearest_dead_end_room(ai_room, &dead_end_room, NULL);
        }

        if (dead_end_room >= 0) {
            facts->target = location_point_room(dead_end_room, 0.0f, 0.0f);
            facts->target_valid = location_point_strategic_valid(&facts->target);
            tt->type = AI_TASK_THIEF_HIDE;
            tt->steal_timer_sec = 0.0f;
            tt->steal_shake_started = false;
            tt->hide_drop_done = false;
            task_set_policy(idx, PERCEPT_MASK_SIGHT, TASK_POLICY_DEFER);
            facts->can_see_target = false;
            meta->status = AI_TASK_STATUS_IDLE;
        } else {
            ai_task_complete_to(meta, AI_TASK_PATROL);
        }
    } else {
        ai_task_complete_to(meta, AI_TASK_PATROL);
    }
}

static void ai_task_thief_hide_tick(int idx, ecs_entity_t e, cmp_ai_facts_t* facts,
                                    cmp_ai_task_t* task, cmp_ai_task_meta_t* meta)
{
    ai_task_thief_t* tt = &task->thief;
    meta->status = AI_TASK_STATUS_RUNNING;
    task_set_policy(idx, PERCEPT_MASK_SIGHT, TASK_POLICY_DEFER);

    if (!tt->hide_drop_done) {
        int tardas_idx = ent_index_checked(tt->target);
        if (thief_turned_away_from_tardas(idx, tardas_idx)) {
            resource_type_t dropped_type = RESOURCE_TYPE_PLASTIC;
            ecs_entity_t thief_e = handle_from_index(idx);
            if (ecs_storage_take_random(thief_e, &dropped_type)) {
                float fx = 0.0f, fy = 1.0f;
                if ((ecs_mask[idx] & CMP_MASK(CMP_VEL)) != 0) {
                    facing_to_vector(cmp_vel[idx].facing.facingDir, &fx, &fy);
                }
                float drop_back = 10.0f;
                if ((ecs_mask[idx] & CMP_MASK(CMP_COL)) != 0) {
                    float r = fmaxf(cmp_col[idx].hx, cmp_col[idx].hy);
                    if (r > 0.0f) drop_back = r + 6.0f;
                }
                ecs_entity_t dropped =
                    spawn_resource_prefab(dropped_type,
                                          cmp_pos[idx].x - fx * drop_back,
                                          cmp_pos[idx].y - fy * drop_back);
                if (ecs_alive_handle(dropped)) {
                    emit_thief_drop_impact(dropped);
                }
            }
            tt->hide_drop_done = true;
        }
    }

    if (!facts->target_valid) {
        ai_task_complete_to(meta, AI_TASK_PATROL);
        return;
    }

    ai_plan_nav_location(e, &facts->target, NAV_GOAL_EXACT_POINT);
    if (cmp_nav_intent[idx].status == NAV_INTENT_REACHED
        || cmp_nav_intent[idx].status == NAV_INTENT_FAILED) {
        ai_task_complete_to(meta, AI_TASK_PATROL);
    }
}

static void ai_task_drone_spot_tick(int idx, ecs_entity_t e, cmp_ai_facts_t* facts,
                                    cmp_ai_task_t* task, cmp_ai_task_meta_t* meta)
{
    ai_task_drone_t* drone = &task->drone;
    const float k_drone_spot_duration_sec = 1.0f;
    const float k_drone_spot_pulse_rad_sec = 6.0f * 2.0f * 3.14159265f;

    meta->status = AI_TASK_STATUS_RUNNING;
    task_set_policy(idx, PERCEPT_MASK_ALL, TASK_POLICY_DROP);
    facts->can_see_target = false;
    facts->target_valid = false;
    cmp_nav_plan_clear(e);
    cmp_nav_intent_clear(e);
    if ((ecs_mask[idx] & CMP_MASK(CMP_VEL)) != 0) {
        cmp_vel[idx].x = 0.0f;
        cmp_vel[idx].y = 0.0f;
    }

    if ((ecs_mask[idx] & CMP_MASK(CMP_SPR)) != 0) {
        bool pulse_on = sinf(drone->spot_timer_sec * k_drone_spot_pulse_rad_sec) > 0.0f;
        if (pulse_on) {
            cmp_spr[idx].fx.highlighted = true;
            cmp_spr[idx].fx.highlight_color = (gfx_color){ .r = 1.0f, .g = 0.1f, .b = 0.1f, .a = 1.0f };
            cmp_spr[idx].fx.highlight_thickness = 2;
        }
    }

    drone->spot_timer_sec += 0.016f;
    if (drone->spot_timer_sec < k_drone_spot_duration_sec) {
        return;
    }

    int base_idx = ent_index_checked(drone->base);
    if (base_idx >= 0 && ecs_alive_idx(base_idx)
        && (ecs_mask[base_idx] & (CMP_MASK(CMP_AI_BASE) | CMP_MASK(CMP_POS) | CMP_MASK(CMP_PERCEPTION_INBOX)))
            == (CMP_MASK(CMP_AI_BASE) | CMP_MASK(CMP_POS) | CMP_MASK(CMP_PERCEPTION_INBOX))) {
        drone->type = AI_TASK_DRONE_RADIO;
        drone->wait_timer_sec = 0.0f;
        drone->return_loc = location_point_invalid();
        drone->return_loc_valid = false;
        meta->status = AI_TASK_STATUS_IDLE;
    } else {
        drone->report_cooldown_sec = 1.0f;
        ai_task_complete_to(meta, AI_TASK_PATROL);
    }
}

static void ai_task_drone_radio_tick(int idx, ecs_entity_t e, cmp_ai_facts_t* facts,
                                     cmp_ai_task_t* task, cmp_ai_task_meta_t* meta)
{
    ai_task_drone_t* drone = &task->drone;
    const float k_drone_arrival_radius_px = 20.0f;
    meta->status = AI_TASK_STATUS_RUNNING;
    task_set_policy(idx, PERCEPT_MASK_SIGHT | PERCEPT_MASK_ALLY | PERCEPT_MASK_SOUND,
                    TASK_POLICY_DROP);
    facts->can_see_target = false;

    int base_idx = ent_index_checked(drone->base);
    if (!(base_idx >= 0 && ecs_alive_idx(base_idx) && (ecs_mask[base_idx] & CMP_MASK(CMP_POS)))) {
        drone->report_cooldown_sec = 1.0f;
        ai_task_complete_to(meta, AI_TASK_PATROL);
        return;
    }

    location_point_t base_loc = location_point_from_world(cmp_pos[base_idx].x, cmp_pos[base_idx].y);
    facts->target = base_loc;
    facts->target_valid = true;
    ai_plan_nav_location(e, &base_loc, NAV_GOAL_EXACT_POINT);

    float dx = cmp_pos[base_idx].x - cmp_pos[idx].x;
    float dy = cmp_pos[base_idx].y - cmp_pos[idx].y;
    if (dx * dx + dy * dy >= k_drone_arrival_radius_px * k_drone_arrival_radius_px) {
        return;
    }

    if ((ecs_mask[base_idx] & CMP_MASK(CMP_PERCEPTION_INBOX)) != 0) {
        perception_event_t ev = {0};
        ev.ally_report.type = PERCEPT_EVENT_ALLY_REPORT;
        ev.ally_report.reporter = handle_from_index(idx);
        ev.ally_report.subject = drone->sighted;
        ev.ally_report.location = drone->sighted_loc;
        (void)cmp_perception_inbox_push(base_idx, &ev);
    }

    drone->type = AI_TASK_DRONE_WAIT;
    drone->wait_timer_sec = 20.0f;
    drone->return_loc = base_loc;
    drone->return_loc_valid = location_point_strategic_valid(&drone->return_loc);
    meta->status = AI_TASK_STATUS_IDLE;
}

static void ai_task_drone_wait_tick(int idx, ecs_entity_t e, cmp_ai_facts_t* facts,
                                    cmp_ai_task_t* task, cmp_ai_task_meta_t* meta)
{
    ai_task_drone_t* drone = &task->drone;
    meta->status = AI_TASK_STATUS_RUNNING;
    task_set_policy(idx, PERCEPT_MASK_SIGHT | PERCEPT_MASK_ALLY | PERCEPT_MASK_SOUND,
                    TASK_POLICY_DROP);
    facts->can_see_target = false;
    cmp_nav_plan_clear(e);
    cmp_nav_intent_clear(e);

    if (drone->wait_timer_sec > 0.0f) {
        drone->wait_timer_sec -= 0.016f;
        if (drone->wait_timer_sec < 0.0f) drone->wait_timer_sec = 0.0f;
    }

    if (drone->wait_timer_sec > 0.0f) return;

    int base_idx = ent_index_checked(drone->base);
    if (base_idx >= 0 && ecs_alive_idx(base_idx) && (ecs_mask[base_idx] & CMP_MASK(CMP_POS))) {
        drone->return_loc = location_point_from_world(cmp_pos[base_idx].x, cmp_pos[base_idx].y);
        drone->return_loc_valid = location_point_strategic_valid(&drone->return_loc);
    }

    if (drone->return_loc_valid) {
        drone->type = AI_TASK_DRONE_RETURN;
        meta->status = AI_TASK_STATUS_IDLE;
    } else {
        drone->report_cooldown_sec = 1.0f;
        ai_task_complete_to(meta, AI_TASK_PATROL);
    }
}

static void ai_task_drone_return_tick(int idx, ecs_entity_t e, cmp_ai_facts_t* facts,
                                      cmp_ai_task_t* task, cmp_ai_task_meta_t* meta)
{
    ai_task_drone_t* drone = &task->drone;
    const float k_drone_arrival_radius_px = 20.0f;
    meta->status = AI_TASK_STATUS_RUNNING;
    task_set_policy(idx, PERCEPT_MASK_SIGHT | PERCEPT_MASK_ALLY | PERCEPT_MASK_SOUND,
                    TASK_POLICY_DROP);
    facts->can_see_target = false;

    if (!drone->return_loc_valid) {
        drone->report_cooldown_sec = 1.0f;
        ai_task_complete_to(meta, AI_TASK_PATROL);
        return;
    }

    facts->target = drone->return_loc;
    facts->target_valid = true;
    ai_plan_nav_location(e, &drone->return_loc, NAV_GOAL_EXACT_POINT);

    float rx = 0.0f, ry = 0.0f;
    if (location_point_resolve_for_nav(&drone->return_loc, &rx, &ry)) {
        float dx = rx - cmp_pos[idx].x;
        float dy = ry - cmp_pos[idx].y;
        if (dx * dx + dy * dy < k_drone_arrival_radius_px * k_drone_arrival_radius_px) {
            drone->report_cooldown_sec = 5.0f;
            drone->wait_timer_sec = 0.0f;
            drone->return_loc_valid = false;
            ai_task_complete_to(meta, AI_TASK_PATROL);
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

void sys_ai_task_execution(float dt)
{
    for (int idx = 0; idx < ECS_MAX_ENTITIES; ++idx) {
        if (!ai_task_entity_ready(idx)) continue;

        ecs_entity_t e = handle_from_index(idx);
        cmp_ai_task_t* task = &cmp_ai_task[idx];
        cmp_ai_task_meta_t* meta = &cmp_ai_task_meta[idx];
        cmp_ai_state_t* ai = &cmp_ai_state[idx];
        cmp_ai_facts_t* facts = &cmp_ai_facts[idx];
        const cmp_ai_patrol_t* patrol =
            ((ecs_mask[idx] & CMP_MASK(CMP_AI_PATROL)) != 0) ? &cmp_ai_patrol[idx] : NULL;

        ai_apply_state_for_task(idx, ai, facts, task->type);
        ai->state_timer += dt;

        switch (task->type) {
            case AI_TASK_IDLE:
                ai_task_idle_tick(e);
                meta->status = AI_TASK_STATUS_RUNNING;
                task_clear_policy(idx);
                break;

            case AI_TASK_PATROL:
                ai_task_patrol_tick(idx, e, ai, meta, patrol, dt);
                break;

            case AI_TASK_SUSPICIOUS:
                ai_task_suspicious_tick(e, ai, meta);
                break;

            case AI_TASK_INVESTIGATE:
                ai_task_investigate_tick(idx, e, ai, facts, meta);
                break;

            case AI_TASK_SEARCH:
                ai_task_search_tick(idx, e, ai, facts, meta);
                break;

            case AI_TASK_ENGAGE:
                ai_task_engage_tick(idx, e, facts, meta);
                break;

            case AI_TASK_RETURN_HOME:
                ai_task_return_home_tick(idx, e, ai, meta);
                break;

            case AI_TASK_THIEF_APPROACH:
                ai_task_thief_approach_tick(idx, e, facts, task, meta, ai);
                break;

            case AI_TASK_THIEF_STEAL:
                ai_task_thief_steal_tick(idx, facts, task, meta);
                break;

            case AI_TASK_THIEF_HIDE:
                ai_task_thief_hide_tick(idx, e, facts, task, meta);
                break;

            case AI_TASK_DRONE_SPOT:
                ai_task_drone_spot_tick(idx, e, facts, task, meta);
                break;

            case AI_TASK_DRONE_RADIO:
                ai_task_drone_radio_tick(idx, e, facts, task, meta);
                break;

            case AI_TASK_DRONE_WAIT:
                ai_task_drone_wait_tick(idx, e, facts, task, meta);
                break;

            case AI_TASK_DRONE_RETURN:
                ai_task_drone_return_tick(idx, e, facts, task, meta);
                break;

            case AI_TASK_THIEF_PATROL:
            case AI_TASK_DRONE_PATROL:
            case AI_TASK_MECH_WAIT:
            case AI_TASK_MECH_HUNT:
            default:
                ai_task_switch(idx, task, meta, ai, facts, ai_default_task_for_role(ai_role_for_idx(idx)));
                break;
        }
    }
}

SYSTEMS_ADAPT_DT(sys_ai_task_execution_adapt, sys_ai_task_execution)
