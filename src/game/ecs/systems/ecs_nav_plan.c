#include "game/ecs/systems/ecs_nav_plan.h"

#include "game/ecs/ecs_game.h"
#include "game/services/navigation/location_point.h"

#include "engine/app/engine_scheduler/engine_scheduler.h"
#include "engine/core/time/time.h"
#include "engine/ecs/core/ecs_core.h"
#include "engine/services/room_graph/room_graph.h"
#include "engine/core/logger/logger.h"
#include "engine/world/world_areas.h"
#include "engine/world/world_query.h"
#include "game/services/doors/door_registry.h"

#include <math.h>
#include <stdio.h>

/* Returns the room the entity occupies.  IN_DOOR uses door rects + optional
   route step; IN_ROOM uses the resolved room id.
   Pass the current strategic plan to prefer the route's expected room when
   the entity is ambiguously placed at a boundary; pass NULL to omit. */
static int nav_plan_entity_room(float px, float py, const cmp_nav_plan_t* plan)
{
    room_id_t rid = ROOM_ID_INVALID;
    world_areas_point_kind_t k = world_areas_room_at_point(px, py, &rid);
    if (k == WORLD_AREAS_POINT_IN_ROOM)
        return (int)rid;

    /* Entity is in a door threshold — check which door it overlaps. */
    const area_door_t* door = world_areas_door_at_point(px, py);
    if (door) {
        /* If we have an active route, prefer the room that matches the
           current route step so we don't accidentally skip a segment. */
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

#if DEBUG_BUILD
static bool g_nav_plan_log;
void nav_plan_debug_set_logging(bool v) { g_nav_plan_log = v; }
bool nav_plan_debug_get_logging(void)   { return g_nav_plan_log; }

// Debug functions for per-entity two_phase_door setting (stored in cmp_nav_plan_t)

static const char* nav_plan_entity_label(int idx)
{
    if ((ecs_mask[idx] & CMP_MASK(CMP_NAME)) && cmp_name[idx].name[0])
        return cmp_name[idx].name;
    return "(unnamed)";
}

/* Door on the upcoming route step (connector lives on steps[step+1]). */
static int nav_plan_approach_connector_id(const cmp_nav_plan_t* plan)
{
    if (!plan || !plan->route_valid) return -1;
    int step = plan->strategic_step_index;
    int n = plan->strategic_route.count;
    if (step + 1 >= n) return -1;
    return plan->strategic_route.steps[step + 1].connector_id;
}

static void nav_plan_fmt_approach_door(const cmp_nav_plan_t* plan, char* out, size_t out_sz)
{
    if (!out || out_sz == 0) return;
    out[0] = '\0';
    int cid = nav_plan_approach_connector_id(plan);
    if (cid < 0) return;
    char cbuf[120];
    door_registry_format_connector(cid, cbuf, sizeof cbuf);
    door_plan_record_t rec;
    if (door_registry_get(cid, &rec)) {
        snprintf(out, out_sz, " toward=%s plan=%s", cbuf, door_registry_plan_state_str(rec.state));
    } else {
        snprintf(out, out_sz, " toward=%s plan=?", cbuf);
    }
}

static void nav_plan_log_replan(int idx, int current_room,
                                const cmp_nav_plan_t* plan, const char* reason)
{
    if (!g_nav_plan_log) return;
    LOGC(LOGCAT_NAV, LOG_LVL_DEBUG,
         "replan %s (%u:%u) reason=%s room=%d goal_room=%d route_len=%d valid=%d",
         nav_plan_entity_label(idx),
         handle_from_index(idx).idx, handle_from_index(idx).gen,
         reason, current_room,
         (int)location_area_room_for_graph(&plan->strategic_goal.area),
         plan->strategic_route.count,
         plan->route_valid ? 1 : 0);
}

static void nav_plan_log_route_details(int idx, int current_room, const cmp_nav_plan_t* plan)
{
    if (!g_nav_plan_log || !plan) return;

    if (!plan->route_valid || !plan->strategic_route.reachable || plan->strategic_route.count == 0) {
        LOGC(LOGCAT_NAV, LOG_LVL_DEBUG,
             "route_steps %s: unreachable room%d -> room%d",
             nav_plan_entity_label(idx),
             current_room,
             (int)location_area_room_for_graph(&plan->strategic_goal.area));
        return;
    }

    char route[512];
    int off = snprintf(route, sizeof(route), "route_steps %s:", nav_plan_entity_label(idx));
    if (off < 0 || off >= (int)sizeof(route)) return;

    for (int i = 0; i < plan->strategic_route.count && off < (int)sizeof(route); ++i) {
        const room_graph_step_t* step = &plan->strategic_route.steps[i];
        off += snprintf(route + off, sizeof(route) - (size_t)off,
                        "%s room%d", i == 0 ? "" : " ->", step->room_id);
        if (off < 0 || off >= (int)sizeof(route)) break;
        if (step->connector_id >= 0) {
            off += snprintf(route + off, sizeof(route) - (size_t)off,
                            "(door%d)", step->connector_id);
            if (off < 0 || off >= (int)sizeof(route)) break;
        }
    }

    route[sizeof(route) - 1] = '\0';
    LOGC(LOGCAT_NAV, LOG_LVL_DEBUG, "%s", route);
}
#endif

/* ====================================================================
   Strategic layer — room-graph route planning
   ==================================================================== */

static float nav_plan_door_cost(int connector_id, void* user)
{
    (void)user;
    door_plan_record_t rec;
    if (!door_registry_get(connector_id, &rec)) return 1.0f;

    switch (rec.state) {
        case DOOR_PLAN_OPEN:            return 0.0f;
        case DOOR_PLAN_CLOSED_OPENABLE: return rec.expected_open_delay_sec;
        case DOOR_PLAN_LOCKED:          return INFINITY;
        case DOOR_PLAN_BLOCKED:         return INFINITY;
    }
    return 1.0f;
}

static bool nav_plan_needs_strategic_replan(const cmp_nav_plan_t* plan)
{
    if (!plan->route_valid)              return true;
    if (!plan->strategic_route.reachable) return true;
    if (plan->strategic_route.count == 0) return true;
    if (plan->semantic_gen_snapshot != door_registry_semantic_generation())
        return true;
    return false;
}

static void nav_plan_do_strategic_replan(cmp_nav_plan_t* plan, int current_room)
{
    if (!location_point_strategic_valid(&plan->strategic_goal)) {
        plan->route_valid = false;
        plan->segment_goal_active = false;
        return;
    }

    room_id_t goal_room = location_area_room_for_graph(&plan->strategic_goal.area);

    /* Already in the goal room — trivial single-step route. */
    if (current_room == (int)goal_room) {
        plan->strategic_route.count = 1;
        plan->strategic_route.steps[0] = (room_graph_step_t){
            .room_id = current_room,
            .connector_id = -1,
        };
        plan->strategic_route.reachable = true;
        plan->strategic_step_index = 0;
        plan->route_valid = true;
        plan->semantic_gen_snapshot = door_registry_semantic_generation();
        plan->segment_goal_active = false;
        return;
    }

    room_graph_route_t route;
    bool found = room_graph_find_route_weighted(
        current_room, goal_room,
        nav_plan_door_cost, NULL, &route);

    if (found && route.reachable) {
        plan->strategic_route = route;
        plan->strategic_step_index = 0;
        plan->route_valid = true;
        plan->semantic_gen_snapshot = door_registry_semantic_generation();
        plan->segment_goal_active = false;
    } else {
        plan->route_valid = false;
        plan->segment_goal_active = false;
    }
}

void sys_nav_plan_strategic(float dt)
{
    (void)dt;
    if (!room_graph_ready()) return;

    for (int idx = 0; idx < ECS_MAX_ENTITIES; ++idx) {
        if (!ecs_alive_idx(idx)) continue;
        const ComponentMask req = CMP_MASK(CMP_NAV_PLAN)
                                | CMP_MASK(CMP_NAV_INTENT)
                                | CMP_MASK(CMP_POS);
        if ((ecs_mask[idx] & req) != req) continue;

        cmp_nav_plan_t* plan = &cmp_nav_plan[idx];

        if (!location_point_strategic_valid(&plan->strategic_goal)) {
            if (plan->segment_goal_active) {
                plan->segment_goal_active = false;
                cmp_nav_intent_clear(handle_from_index(idx));
            }
            continue;
        }

        int current_room = nav_plan_entity_room(
            cmp_pos[idx].x, cmp_pos[idx].y, plan);

        if (nav_plan_needs_strategic_replan(plan)) {
#if DEBUG_BUILD
            const char* reason = "replan";
            if (!plan->route_valid || !plan->strategic_route.reachable
                || plan->strategic_route.count == 0)
                reason = "invalid_route";
            else if (plan->semantic_gen_snapshot
                     != door_registry_semantic_generation())
                reason = "door_semantic_gen";
            nav_plan_log_replan(idx, current_room, plan, reason);
            if (ai_debug_get_logging() || g_nav_plan_log) {
                float sgx = 0.0f, sgy = 0.0f;
                char rbuf[64];
                snprintf(rbuf, sizeof rbuf, "strategic_replan_%s", reason);
                if (location_point_resolve_for_nav(&plan->strategic_goal, &sgx, &sgy))
                    nav_plan_debug_log_area_context(
                        rbuf, cmp_pos[idx].x, cmp_pos[idx].y, sgx, sgy, plan);
            }
#endif
#if DEBUG_BUILD
            double t0 = time_now();
#endif
            nav_plan_do_strategic_replan(plan, current_room);
#if DEBUG_BUILD
            double t1 = time_now();
            if (ai_debug_get_logging() || g_nav_plan_log) {
                LOGC(LOGCAT_NAV, LOG_LVL_DEBUG,
                     "route %s (%u:%u) room=%d goal_room=%d valid=%d reachable=%d steps=%d step_idx=%d t=%.2fms",
                     nav_plan_entity_label(idx),
                     handle_from_index(idx).idx, handle_from_index(idx).gen,
                     current_room,
                     (int)location_area_room_for_graph(&plan->strategic_goal.area),
                     plan->route_valid ? 1 : 0,
                     plan->strategic_route.reachable ? 1 : 0,
                     plan->strategic_route.count,
                     plan->strategic_step_index,
                     (t1 - t0) * 1000.0);
                nav_plan_log_route_details(idx, current_room, plan);
            }
#endif
        }
    }
}

#if DEBUG_BUILD
void nav_plan_debug_log_area_context(const char* reason,
                                     float entity_x, float entity_y,
                                     float goal_x, float goal_y,
                                     const cmp_nav_plan_t* plan)
{
    LOGC(LOGCAT_NAV, LOG_LVL_DEBUG, "replan_areas: %s", reason ? reason : "?");
    world_areas_debug_log_point("entity", entity_x, entity_y);
    world_areas_debug_log_point("goal", goal_x, goal_y);
    if (plan) {
        int er = nav_plan_entity_room(entity_x, entity_y, plan);
        int gr = nav_plan_entity_room(goal_x, goal_y, plan);
        LOGC(LOGCAT_NAV, LOG_LVL_DEBUG,
             "plan_entity_room (segment/strategic room id; may differ from rect_room in door threshold): entity=%d goal=%d route_valid=%d step=%d/%d",
             er, gr,
             plan->route_valid ? 1 : 0,
             plan->strategic_step_index,
             plan->strategic_route.count);
    }
}

static void nav_plan_debug_areas_entity_and_intent_goal(int idx, const char* reason,
                                                        const cmp_nav_plan_t* plan)
{
    if (!ai_debug_get_logging() && !g_nav_plan_log) return;
    nav_plan_debug_log_area_context(reason,
                                  cmp_pos[idx].x, cmp_pos[idx].y,
                                  cmp_nav_intent[idx].goal_x, cmp_nav_intent[idx].goal_y,
                                  plan);
}
#endif

static bool nav_plan_try_connector_room_or_center(int connector_id, int room_id,
                                                  float* out_x, float* out_y)
{
    if (connector_id < 0) return false;
    if (room_id >= 0 &&
        door_registry_connector_room_point(connector_id, room_id, out_x, out_y))
        return true;
    return door_registry_connector_center(connector_id, out_x, out_y);
}

static bool nav_plan_point_in_room(float x, float y, int room_id)
{
    room_id_t rid = ROOM_ID_INVALID;
    world_areas_point_kind_t k = world_areas_room_at_point(x, y, &rid);
    return (k == WORLD_AREAS_POINT_IN_ROOM && (int)rid == room_id);
}

static bool nav_plan_point_walkable_for_entity(int idx, float x, float y)
{
    float hx = 0.0f;
    float hy = 0.0f;
    if ((ecs_mask[idx] & CMP_MASK(CMP_COL)) != 0) {
        hx = cmp_col[idx].hx;
        hy = cmp_col[idx].hy;
    }
    return world_is_walkable_rect_px(x, y, hx, hy);
}

static bool nav_plan_find_reachable_near_point(int idx, int room_id,
                                                float target_x, float target_y,
                                                float* out_x, float* out_y)
{
    if (room_id < 0 || !out_x || !out_y) return false;

    float best_x = 0.0f;
    float best_y = 0.0f;
    float best_d2 = INFINITY;
    bool found = false;

    const int radii[] = { 0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96 };
    const int radii_count = (int)(sizeof(radii) / sizeof(radii[0]));

    for (int ri = 0; ri < radii_count; ++ri) {
        int r = radii[ri];
        if (r == 0) {
            if (nav_plan_point_in_room(target_x, target_y, room_id)
                && nav_plan_point_walkable_for_entity(idx, target_x, target_y)) {
                *out_x = target_x;
                *out_y = target_y;
                return true;
            }
            continue;
        }

        for (int ox = -r; ox <= r; ox += 8) {
            float cx_top = target_x + (float)ox;
            float cy_top = target_y - (float)r;
            if (nav_plan_point_in_room(cx_top, cy_top, room_id)
                && nav_plan_point_walkable_for_entity(idx, cx_top, cy_top)) {
                float dx = cx_top - target_x;
                float dy = cy_top - target_y;
                float d2 = dx * dx + dy * dy;
                if (d2 < best_d2) {
                    best_d2 = d2;
                    best_x = cx_top;
                    best_y = cy_top;
                    found = true;
                }
            }

            float cx_bot = target_x + (float)ox;
            float cy_bot = target_y + (float)r;
            if (nav_plan_point_in_room(cx_bot, cy_bot, room_id)
                && nav_plan_point_walkable_for_entity(idx, cx_bot, cy_bot)) {
                float dx = cx_bot - target_x;
                float dy = cy_bot - target_y;
                float d2 = dx * dx + dy * dy;
                if (d2 < best_d2) {
                    best_d2 = d2;
                    best_x = cx_bot;
                    best_y = cy_bot;
                    found = true;
                }
            }
        }

        for (int oy = -r + 8; oy <= r - 8; oy += 8) {
            float cx_left = target_x - (float)r;
            float cy_left = target_y + (float)oy;
            if (nav_plan_point_in_room(cx_left, cy_left, room_id)
                && nav_plan_point_walkable_for_entity(idx, cx_left, cy_left)) {
                float dx = cx_left - target_x;
                float dy = cy_left - target_y;
                float d2 = dx * dx + dy * dy;
                if (d2 < best_d2) {
                    best_d2 = d2;
                    best_x = cx_left;
                    best_y = cy_left;
                    found = true;
                }
            }

            float cx_right = target_x + (float)r;
            float cy_right = target_y + (float)oy;
            if (nav_plan_point_in_room(cx_right, cy_right, room_id)
                && nav_plan_point_walkable_for_entity(idx, cx_right, cy_right)) {
                float dx = cx_right - target_x;
                float dy = cy_right - target_y;
                float d2 = dx * dx + dy * dy;
                if (d2 < best_d2) {
                    best_d2 = d2;
                    best_x = cx_right;
                    best_y = cy_right;
                    found = true;
                }
            }
        }

        if (found) {
            *out_x = best_x;
            *out_y = best_y;
            return true;
        }
    }

    return false;
}

static void nav_plan_apply_goal_rule(int idx, const cmp_nav_plan_t* plan,
                                     float* inout_x, float* inout_y)
{
    if (!plan || !inout_x || !inout_y) return;
    if (plan->goal_rule != NAV_GOAL_REACHABLE_NEAR_POINT) return;

    int count = plan->strategic_route.count;
    int step = plan->strategic_step_index;
    if (!plan->route_valid || step < 0 || step >= count) return;

    /* Only adjust the final strategic goal. Door/segment waypoints stay exact. */
    if (step < count - 1) return;

    int goal_room = (int)location_area_room_for_graph(&plan->strategic_goal.area);
    if (goal_room < 0) return;

    float gx = *inout_x;
    float gy = *inout_y;
    if (nav_plan_find_reachable_near_point(idx, goal_room, gx, gy, inout_x, inout_y)) {
#if DEBUG_BUILD
        if ((ai_debug_get_logging() || g_nav_plan_log)
            && (fabsf(*inout_x - gx) > 0.01f || fabsf(*inout_y - gy) > 0.01f)) {
            LOGC(LOGCAT_NAV, LOG_LVL_DEBUG,
                 "goal_rule %s exact=(%.0f,%.0f) -> reachable_near=(%.0f,%.0f) room=%d",
                 nav_plan_entity_label(idx), gx, gy, *inout_x, *inout_y, goal_room);
        }
#endif
    }
}

static int nav_plan_step_entry_connector(const cmp_nav_plan_t* plan, int step)
{
    if (!plan || !plan->route_valid) return -1;
    if (step < 0 || step >= plan->strategic_route.count) return -1;
    return plan->strategic_route.steps[step].connector_id;
}

/* ====================================================================
   Segment layer — converts route steps to world-space nav-intent goals
   ==================================================================== */

/* Resolve the world-space goal for the current route segment.
   Door-crossing segments target the near-side trigger point inside the current
   room only.  After the entity reaches it and the door opens, the route step
   is advanced.  During handoff, A* can be widened to include adjacent route
   rooms so crossing remains valid at door thresholds.
   two_phase_door policy:
     - ON  => always use an intermediate entry/trigger point on handoff steps
     - OFF => never stop at an explicit entry point; target connector triggers */
static bool nav_plan_resolve_segment_goal(const cmp_nav_plan_t* plan,
                                          int current_room,
                                          float* out_x, float* out_y,
                                          int* out_exit_room_id)
{
    if (out_exit_room_id) *out_exit_room_id = -1;
    if (!plan->route_valid) return false;

    float sg_x, sg_y;
    if (!location_point_resolve_for_nav(&plan->strategic_goal, &sg_x, &sg_y))
        return false;

    int step  = plan->strategic_step_index;
    int count = plan->strategic_route.count;
    int step_room = (step >= 0 && step < count)
        ? plan->strategic_route.steps[step].room_id
        : -1;

    /* Handoff rule: step was just advanced but the entity is still physically
       in the previous room (common right after door-open advance).  Widen A*
       to span current_room + step_room so the entity can cross naturally. */
    if (out_exit_room_id && current_room >= 0 && step_room >= 0 && step_room != current_room) {
        *out_exit_room_id = step_room;
    }

    /* Final route step:
       - same room as step room: go directly to strategic goal
       - handoff into final room: phase2 ON does entry-point hop first */
    if (step >= count - 1) {
        int final_step_room = (step >= 0 && step < count) ? plan->strategic_route.steps[step].room_id : -1;
        /* Handoff into final room:
           - phase2 ON: first target the final room entry point for this step's connector
           - phase2 OFF: go straight to strategic goal */
        if (final_step_room >= 0 && current_room >= 0 && current_room != final_step_room) {
            if (out_exit_room_id) *out_exit_room_id = final_step_room;
            if (plan->two_phase_door) {
                int entry_connector = nav_plan_step_entry_connector(plan, step);
                if (nav_plan_try_connector_room_or_center(entry_connector, final_step_room, out_x, out_y))
                    return true;
            }
        }
        *out_x = sg_x;
        *out_y = sg_y;
        return true;
    }

    int next_step    = step + 1;
    int connector_id = plan->strategic_route.steps[next_step].connector_id;
    if (connector_id < 0) {
        *out_x = sg_x;
        *out_y = sg_y;
        return true;
    }

    int near_room = plan->strategic_route.steps[step].room_id;
    int far_room  = plan->strategic_route.steps[next_step].room_id;

    if (current_room == near_room) {
        /* No handoff: entity is in the correct step room.
           Target the near-side trigger of the NEXT connector.
           Widen A* to include far_room so threshold/gateway cells at the
           door boundary are reachable.  Physical door collision prevents
           crossing before the door actually opens. */
        if (out_exit_room_id && far_room >= 0) *out_exit_room_id = far_room;
        return nav_plan_try_connector_room_or_center(connector_id, near_room, out_x, out_y);
    }

    /* Handoff: entity is still in the previous room after a step advance.
       Phase2 ON: target the entry point to cross naturally.
       Phase2 OFF: skip the explicit entry stop and target the next connector trigger. */
    if (plan->two_phase_door) {
        /* Phase2 ON: target the ENTRY POINT of near_room (steps[step].connector_id).
           This gets us into the step room naturally. */
        int entry_connector = nav_plan_step_entry_connector(plan, step);
        if (nav_plan_try_connector_room_or_center(entry_connector, near_room, out_x, out_y))
            return true;
        /* No entry connector (first step or unexpected): fall back to next trigger. */
        return nav_plan_try_connector_room_or_center(connector_id, near_room, out_x, out_y);
    } else {
        /* Phase2 OFF: still route through the next connector trigger in near_room.
           This preserves the "no explicit entry stop" behavior while avoiding
           unreachable strategic goals when another closed connector is ahead. */
        if (current_room >= 0 && near_room >= 0) {
            *out_exit_room_id = near_room;
        }
        return nav_plan_try_connector_room_or_center(connector_id, near_room, out_x, out_y);
    }
}

/* Has the entity spatially crossed into the next route segment?
   Used only for plain (non-door) segments.  Door-crossing segments use
   NAV_INTENT_REACHED + door-open check instead. */
static bool nav_plan_should_advance_segment(const cmp_nav_plan_t* plan,
                                             float px, float py,
                                             int current_room)
{
    if (!plan->route_valid) return false;
    int next_step = plan->strategic_step_index + 1;
    if (next_step >= plan->strategic_route.count) return false;

    float reach = 0.0f;

    /* 1. Entity entered the next room in the route. */
    int next_room = plan->strategic_route.steps[next_step].room_id;
    if (next_room >= 0 && current_room == next_room) return true;

    /* 2. Entity reached the door approach point. */
    float dx = px - plan->segment_goal_x;
    float dy = py - plan->segment_goal_y;
    if (dx * dx + dy * dy <= reach * reach) return true;

    /* 3. Entity is near the door center (fallback for ambiguous room
          boundaries in the door area). */
    int connector_id = plan->strategic_route.steps[next_step].connector_id;
    if (connector_id >= 0) {
        float door_x, door_y;
        if (door_registry_connector_center(connector_id, &door_x, &door_y)) {
            dx = px - door_x;
            dy = py - door_y;
            if (dx * dx + dy * dy <= reach * reach) return true;
        }
    }

    return false;
}

/* Returns true if plan->segment_goal matches the near-side trigger point of
   the connector at next_step in near_room.  Used to distinguish a genuine
   door-trigger wait from an intermediate handoff entry point. */
static bool nav_plan_segment_goal_is_door_trigger(const cmp_nav_plan_t* plan,
                                                   int near_room, int next_step)
{
    if (!plan || !plan->route_valid) return false;
    if (next_step < 0 || next_step >= plan->strategic_route.count) return false;
    int connector_id = plan->strategic_route.steps[next_step].connector_id;
    if (connector_id < 0) return false;

    float tx, ty;
    if (door_registry_connector_room_point(connector_id, near_room, &tx, &ty)) {
        float dx = plan->segment_goal_x - tx;
        float dy = plan->segment_goal_y - ty;
        if (dx * dx + dy * dy < 4.0f) return true;
    }
    if (door_registry_connector_center(connector_id, &tx, &ty)) {
        float dx = plan->segment_goal_x - tx;
        float dy = plan->segment_goal_y - ty;
        if (dx * dx + dy * dy < 4.0f) return true;
    }
    return false;
}

/* Door-crossing phase gate:
   once we have reached the near side, wait there until the linked connector
   is actually OPEN before advancing to the next route step. */
static bool nav_plan_connector_is_open_for_step(const cmp_nav_plan_t* plan, int step)
{
    if (!plan || !plan->route_valid) return false;
    int next_step = step + 1;
    if (next_step < 0 || next_step >= plan->strategic_route.count) return false;

    int connector_id = plan->strategic_route.steps[next_step].connector_id;
    if (connector_id < 0) return true;

    door_plan_record_t rec;
    if (!door_registry_get(connector_id, &rec)) return false;
    return rec.state == DOOR_PLAN_OPEN;
}

/* Push a new segment goal into the low-level nav intent.
   nav_room_id / nav_exit_room_id constrain A* to the relevant rooms:
     nav_room_id    = current room (entity's room at segment assignment time)
     nav_exit_room_id = next room in the route for door-crossing segments, else -1 */
static void nav_plan_assign_segment_goal(int idx, cmp_nav_plan_t* plan,
                                          cmp_nav_intent_t* nav,
                                          float gx, float gy,
                                          int nav_room_id, int nav_exit_room_id)
{
    plan->segment_goal_x      = gx;
    plan->segment_goal_y      = gy;
    plan->segment_goal_active = true;

    /* Skip if already navigating to essentially the same point with the same
       room scope — avoid re-triggering A* every frame. */
    const float dx = gx - nav->goal_x;
    const float dy = gy - nav->goal_y;
    const bool same_goal = (dx * dx + dy * dy < 1.0f);
    const bool same_scope = (nav->nav_room_id == nav_room_id &&
                              nav->nav_exit_room_id == nav_exit_room_id);
    if (same_goal && same_scope && nav->status == NAV_INTENT_ACTIVE)
        return;

    /* If we're reassigning the same goal that already failed, preserve
       fail_count so the segment layer can detect persistent failure
       instead of spamming A* every frame. */
    int prev_fails = (same_goal && same_scope) ? nav->fail_count : 0;

#if DEBUG_BUILD
    if (ai_debug_get_logging() || g_nav_plan_log) {
        char dextra[160] = "";
        nav_plan_fmt_approach_door(plan, dextra, sizeof dextra);
        LOGC(LOGCAT_NAV, LOG_LVL_DEBUG,
             "seg %s assign goal=(%.0f,%.0f) step=%d/%d goal_room=%d room=%d exit_room=%d fails=%d%s",
             nav_plan_entity_label(idx), gx, gy,
             plan->strategic_step_index, plan->strategic_route.count,
             (int)location_area_room_for_graph(&plan->strategic_goal.area),
             nav_room_id, nav_exit_room_id,
             prev_fails,
             dextra);
    }
#endif

    nav->goal_x              = gx;
    nav->goal_y              = gy;
    nav->nav_room_id         = nav_room_id;
    nav->nav_exit_room_id    = nav_exit_room_id;
    {
        float spd = plan->move_speed;
        if ((ecs_mask[idx] & CMP_MASK(CMP_VEL)) != 0 && cmp_vel[idx].move_speed > 0.0f)
            spd = cmp_vel[idx].move_speed;
        nav->move_speed = spd;
    }
    nav->waypoint_index   = 0;
    nav->fail_count       = prev_fails;
    nav->repath_timer_sec = 0.0f;
    nav->stuck_timer_sec  = 0.0f;
    nav->last_progress_x  = cmp_pos[idx].x;
    nav->last_progress_y  = cmp_pos[idx].y;
    nav->status           = NAV_INTENT_PENDING;
}

void sys_nav_plan_segment(float dt)
{
    (void)dt;

    for (int idx = 0; idx < ECS_MAX_ENTITIES; ++idx) {
        if (!ecs_alive_idx(idx)) continue;
        const ComponentMask req = CMP_MASK(CMP_NAV_PLAN)
                                | CMP_MASK(CMP_NAV_INTENT)
                                | CMP_MASK(CMP_POS);
        if ((ecs_mask[idx] & req) != req) continue;

        cmp_nav_plan_t*  plan = &cmp_nav_plan[idx];
        cmp_nav_intent_t* nav = &cmp_nav_intent[idx];

        if (!plan->route_valid
            || !location_point_strategic_valid(&plan->strategic_goal))
            continue;

        float px = cmp_pos[idx].x;
        float py = cmp_pos[idx].y;
        int current_room = nav_plan_entity_room(px, py, plan);

        /* ── Advance / transition past the current segment ──────────── */
        if (plan->segment_goal_active) {
            int step      = plan->strategic_step_index;
            int count     = plan->strategic_route.count;
            int next_step = step + 1;

            bool is_door_crossing = (next_step < count)
                && (plan->strategic_route.steps[next_step].connector_id >= 0);

            if (is_door_crossing) {
                /* ── Door-crossing: wait at near-side trigger until open ──
                   Entity walks to the near-side door point (A* in current room).
                   Once REACHED, wait for the door to actually open, then advance
                   the route step. The resolver then applies two_phase_door
                   policy for the next segment assignment.
                   Special case: if the segment goal was an intermediate handoff
                   entry point (not the actual trigger), clear and re-resolve so
                   the entity gets the real trigger goal now that it is in step_room. */
                if (nav->status == NAV_INTENT_REACHED) {
                    if (!nav_plan_connector_is_open_for_step(plan, step)) {
                        int near_room = plan->strategic_route.steps[step].room_id;
                        if (!nav_plan_segment_goal_is_door_trigger(plan, near_room, next_step)) {
                            /* Intermediate entry point reached — re-resolve for proper trigger. */
                            plan->segment_goal_active = false;
                            /* Fall through to assign the correct trigger goal this tick. */
                        } else {
                            continue;  /* at actual trigger, wait for door */
                        }
                    } else {
#if DEBUG_BUILD
                        if (ai_debug_get_logging() || g_nav_plan_log) {
                            char dextra[160] = "";
                            nav_plan_fmt_approach_door(plan, dextra, sizeof dextra);
                            LOGC(LOGCAT_NAV, LOG_LVL_DEBUG,
                                 "seg %s door trigger reached, door open -> advance step %d->%d room=%d (phase2=%s)%s",
                                 nav_plan_entity_label(idx), step, next_step, current_room,
                                 plan->two_phase_door ? "ON" : "OFF",
                                 dextra);
                        }
#endif
                        plan->segment_goal_active = false;
                        // Always advance step; handoff logic handles both phase2 modes
                        plan->strategic_step_index++;
                    }
                } else if (nav->status == NAV_INTENT_FAILED && nav->fail_count >= 3) {
#if DEBUG_BUILD
                    if (ai_debug_get_logging() || g_nav_plan_log) {
                        char dextra[160] = "";
                        nav_plan_fmt_approach_door(plan, dextra, sizeof dextra);
                        LOGC(LOGCAT_NAV, LOG_LVL_DEBUG,
                             "seg %s door approach failed %d times, forcing replan (step=%d room=%d)%s",
                             nav_plan_entity_label(idx), nav->fail_count,
                             step, current_room, dextra);
                        nav_plan_debug_areas_entity_and_intent_goal(
                            idx, "segment_force_replan_door_fail3", plan);
                    }
#endif
                    plan->segment_goal_active = false;
                    plan->route_valid = false;
                    nav->fail_count = 0;
                } else if (nav->status == NAV_INTENT_FAILED) {
#if DEBUG_BUILD
                    if (ai_debug_get_logging() || g_nav_plan_log) {
                        char dextra[160] = "";
                        nav_plan_fmt_approach_door(plan, dextra, sizeof dextra);
                        LOGC(LOGCAT_NAV, LOG_LVL_DEBUG,
                             "repath %s reason=astar_retry (waiting_at_door_segment) step=%d fails=%d room=%d%s",
                             nav_plan_entity_label(idx),
                             step, nav->fail_count, current_room,
                             dextra);
                        nav_plan_debug_areas_entity_and_intent_goal(
                            idx, "astar_retry_door_segment", plan);
                    }
#endif
                    nav->status = NAV_INTENT_PENDING;
                    nav_path_reset(&nav->path);
                }

            } else {
                /* ── Plain segment: in-room or final approach ── */
                bool crossed = (step < count - 1)
                    && nav_plan_should_advance_segment(plan, px, py, current_room);

                if (crossed) {
#if DEBUG_BUILD
                    if (ai_debug_get_logging() || g_nav_plan_log) {
                        LOGC(LOGCAT_NAV, LOG_LVL_DEBUG,
                             "seg %s advance step %d->%d (crossed) room=%d",
                             nav_plan_entity_label(idx),
                             step, next_step, current_room);
                    }
#endif
                    plan->segment_goal_active = false;
                    plan->strategic_step_index++;

                } else if (nav->status == NAV_INTENT_REACHED) {
                    plan->segment_goal_active = false;
                    if (step < count - 1
                            && current_room
                                   != (int)location_area_room_for_graph(
                                       &plan->strategic_goal.area)) {
#if DEBUG_BUILD
                        if (ai_debug_get_logging() || g_nav_plan_log) {
                            LOGC(LOGCAT_NAV, LOG_LVL_DEBUG,
                                 "seg %s advance step %d->%d (nav_reached) room=%d goal_room=%d",
                                 nav_plan_entity_label(idx),
                                 step, next_step,
                                 current_room,
                                 (int)location_area_room_for_graph(
                                     &plan->strategic_goal.area));
                        }
#endif
                        plan->strategic_step_index++;
                    }

                } else if (nav->status == NAV_INTENT_FAILED) {
                    if (nav->fail_count >= 3) {
#if DEBUG_BUILD
                        if (ai_debug_get_logging() || g_nav_plan_log) {
                            LOGC(LOGCAT_NAV, LOG_LVL_DEBUG,
                                 "seg %s path failed %d times, forcing replan (step=%d room=%d)",
                                 nav_plan_entity_label(idx), nav->fail_count,
                                 step, current_room);
                            nav_plan_debug_areas_entity_and_intent_goal(
                                idx, "segment_force_replan_plain_fail3", plan);
                        }
#endif
                        plan->segment_goal_active = false;
                        plan->route_valid = false;
                        nav->fail_count = 0;
                    } else {
#if DEBUG_BUILD
                        if (ai_debug_get_logging() || g_nav_plan_log) {
                            LOGC(LOGCAT_NAV, LOG_LVL_DEBUG,
                                 "repath %s reason=astar_retry (plain_segment) step=%d fails=%d room=%d",
                                 nav_plan_entity_label(idx),
                                 step, nav->fail_count, current_room);
                            nav_plan_debug_areas_entity_and_intent_goal(
                                idx, "astar_retry_plain_segment", plan);
                        }
#endif
                        nav->status = NAV_INTENT_PENDING;
                        nav_path_reset(&nav->path);
                    }
                }
            }
        }

        /* ── Assign next segment goal ───────────────────────────────── */
        if (!plan->segment_goal_active) {
            float gx, gy;
            int exit_room = -1;
            if (!nav_plan_resolve_segment_goal(plan, current_room, &gx, &gy, &exit_room))
                continue;
            nav_plan_apply_goal_rule(idx, plan, &gx, &gy);
            nav_plan_assign_segment_goal(idx, plan, nav, gx, gy, current_room, exit_room);
        }
    }
}

SYSTEMS_ADAPT_DT(sys_nav_plan_strategic_adapt, sys_nav_plan_strategic)
SYSTEMS_ADAPT_DT(sys_nav_plan_segment_adapt, sys_nav_plan_segment)
