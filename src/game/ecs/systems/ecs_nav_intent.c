#include "game/ecs/ecs_game.h"

#if DEBUG_BUILD
#include "game/ecs/systems/ecs_nav_plan.h"
#endif

#include "engine/app/engine_scheduler/engine_scheduler.h"
#include "engine/core/time/time.h"
#include "engine/core/logger/logger.h"
#include "engine/debug/profile_trace/profiler_trace.h"
#include "engine/services/navigation/navigation.h"
#include "game/services/navigation/nav_dynamic_occupancy.h"
#include "engine/world/world_areas.h"
#include "engine/world/world_map.h"
#include "engine/world/world_query.h"
#include "game/services/doors/door_registry.h"

#include <math.h>
#include <stdio.h>

static nav_dynamic_occupancy_t g_nav_dyn_occ_scratch = {0};
static bool g_nav_dyn_occ_scratch_init = false;

#if DEBUG_BUILD
static int g_nav_follow_last_room[ECS_MAX_ENTITIES];
static bool g_nav_follow_last_room_init = false;
#endif

static facing_t dir_from_axis(float move_x, float move_y, facing_t fallback)
{
    if (move_x == 0.0f && move_y == 0.0f) {
        return fallback;
    }

    /* Use angle-based partitioning: divide circle into 8 sections (45° each).
       Angles: 0° = East, 90° = South (Y-down), 180° = West, 270° = North */
    float angle = atan2f(move_y, move_x);

    /* Convert to 0-360 range for easier partitioning */
    if (angle < 0.0f) angle += 2.0f * 3.14159265359f;

    /* Partition into 8 directions (each 45°) for Y-down coordinates */
    if (angle < 0.39270f || angle >= 6.10865f) return DIR_EAST;       /* ±22.5° around 0° */
    if (angle < 1.17810f) return DIR_SOUTHEAST;                        /* 22.5° to 67.5° */
    if (angle < 1.96350f) return DIR_SOUTH;                            /* 67.5° to 112.5° */
    if (angle < 2.74889f) return DIR_SOUTHWEST;                        /* 112.5° to 157.5° */
    if (angle < 3.53429f) return DIR_WEST;                             /* 157.5° to 202.5° */
    if (angle < 4.31969f) return DIR_NORTHWEST;                        /* 202.5° to 247.5° */
    if (angle < 5.10509f) return DIR_NORTH;                            /* 247.5° to 292.5° */
    return DIR_NORTHEAST;                                               /* 292.5° to 337.5° */
}

#if DEBUG_BUILD
static const char* nav_intent_entity_label(int idx)
{
    if ((ecs_mask[idx] & CMP_MASK(CMP_NAME)) && cmp_name[idx].name[0])
        return cmp_name[idx].name;
    return "(unnamed)";
}

static const char* nav_result_str(nav_result_t r)
{
    switch (r) {
        case NAV_RESULT_OK:              return "OK";
        case NAV_RESULT_ALREADY_THERE:   return "ALREADY_THERE";
        case NAV_RESULT_UNREACHABLE:     return "UNREACHABLE";
        case NAV_RESULT_BUDGET_EXCEEDED: return "BUDGET_EXCEEDED";
        case NAV_RESULT_INVALID_QUERY:   return "INVALID_QUERY";
        default:                         return "?";
    }
}

static bool nav_intent_debug_logging_enabled(void)
{
    return ai_debug_get_logging() || nav_plan_debug_get_logging();
}
#endif

static void snap_axis_to_eight_way(float* move_x, float* move_y)
{
    if (!move_x || !move_y) return;

    const float raw_x = *move_x;
    const float raw_y = *move_y;
    float axis_x = 0.0f;
    float axis_y = 0.0f;

    /* Threshold to ignore tiny floating-point errors from normalization.
       Values below this are treated as zero to avoid false diagonal snaps. */
    const float SNAP_THRESHOLD = 0.1f;

    if (fabsf(raw_x) >= SNAP_THRESHOLD) {
        axis_x = (raw_x > 0.0f) ? 1.0f : -1.0f;
    }

    if (fabsf(raw_y) >= SNAP_THRESHOLD) {
        axis_y = (raw_y > 0.0f) ? 1.0f : -1.0f;
    }

    if (axis_x != 0.0f && axis_y != 0.0f) {
        const float diag = 0.70710678f;
        axis_x *= diag;
        axis_y *= diag;
    }

    *move_x = axis_x;
    *move_y = axis_y;
}

static void nav_stop(int idx)
{
    if ((ecs_mask[idx] & CMP_MASK(CMP_VEL)) == 0) return;
    cmp_vel[idx].x = 0.0f;
    cmp_vel[idx].y = 0.0f;
}

static bool nav_reached_goal(int idx, const cmp_nav_intent_t* nav)
{
    const float dx = nav->goal_x - cmp_pos[idx].x;
    const float dy = nav->goal_y - cmp_pos[idx].y;
    return dx * dx + dy * dy < 1.0f;
}

typedef struct {
    int room_id;       /* confine A* to this room (-1 = unrestricted) */
    int exit_room_id;  /* also allow this room for door-crossing segments (-1 = none) */
} nav_room_ctx_t;

typedef struct {
    nav_room_ctx_t room;
    const nav_dynamic_occupancy_t* dyn_occ;
} nav_walk_ctx_t;

/* Global walkability: full map, no room restriction. */
static bool nav_walkable_global(float cx, float cy, float hx, float hy, void* user)
{
    (void)user;
    return world_is_walkable_rect_px(cx, cy, hx, hy);
}

static uint8_t nav_extra_cost_global(float cx, float cy, float hx, float hy, void* user)
{
    const nav_walk_ctx_t* ctx = (const nav_walk_ctx_t*)user;
    if (!ctx || !ctx->dyn_occ) return 0;
    return nav_dynamic_occupancy_rect_cost(ctx->dyn_occ, cx, cy, hx, hy);
}

/* Room-scoped walkability:
   Same collision truth as movement plus a room-membership filter.
   Door-neighbor ids are allowed so composite rooms (multiple rects / odd labels)
   stay connected; walkability still comes from world_is_walkable_rect_px. */
static bool nav_walkable_room_scoped(float cx, float cy, float hx, float hy, void* user)
{
    const nav_walk_ctx_t* ctx = (const nav_walk_ctx_t*)user;

    if (!world_is_walkable_rect_px(cx, cy, hx, hy)) return false;

    if (ctx && ctx->room.room_id >= 0) {
        int cell_room = world_areas_room_id_for_nav_walk(cx, cy);
        if (!world_areas_nav_scoped_room_allows(
                ctx->room.room_id, ctx->room.exit_room_id, cell_room)) {
            return false;
        }
    }

    return true;
}

static uint8_t nav_extra_cost_room_scoped(float cx, float cy, float hx, float hy, void* user)
{
    const nav_walk_ctx_t* ctx = (const nav_walk_ctx_t*)user;
    if (!ctx || !ctx->dyn_occ) return 0;
    return nav_dynamic_occupancy_rect_cost(ctx->dyn_occ, cx, cy, hx, hy);
}

static void nav_rebuild_path(int idx, cmp_nav_intent_t* nav)
{
    ProfilerSubscopeHandle rebuild_scope = PROFILE_SUB_BEGIN("nav_rebuild_path");
    float hx = 0.0f;
    float hy = 0.0f;
    if (ecs_mask[idx] & CMP_MASK(CMP_COL)) {
        hx = cmp_col[idx].hx;
        hy = cmp_col[idx].hy;
    }

    if (!g_nav_dyn_occ_scratch_init) {
        nav_dynamic_occupancy_init(&g_nav_dyn_occ_scratch);
        g_nav_dyn_occ_scratch_init = true;
    }
    ProfilerSubscopeHandle dyn_occ_scope = PROFILE_SUB_BEGIN("dynamic_occupancy_build");
    const bool dyn_occ_ready = nav_dynamic_occupancy_build(
        &g_nav_dyn_occ_scratch, idx, nav->nav_room_id, nav->nav_exit_room_id);
    PROFILE_SUB_END(dyn_occ_scope);

    nav_walk_ctx_t walk_ctx = {
        .room = { nav->nav_room_id, nav->nav_exit_room_id },
        .dyn_occ = dyn_occ_ready ? &g_nav_dyn_occ_scratch : NULL,
    };
    bool use_room_scope = (nav->nav_room_id >= 0);

    nav_query_t query = {
        .start_x = cmp_pos[idx].x,
        .start_y = cmp_pos[idx].y,
        .goal_x = nav->goal_x,
        .goal_y = nav->goal_y,
        .hx = hx,
        .hy = hy,
        .max_nodes = 4096,
        .flags = NAV_FLAG_ALLOW_DIAGONAL,
        .walkable_fn   = use_room_scope ? nav_walkable_room_scoped : nav_walkable_global,
        .extra_cost_fn = use_room_scope ? nav_extra_cost_room_scoped : nav_extra_cost_global,
        .walkable_user = &walk_ctx,
    };

#if DEBUG_BUILD
    double t0 = time_now();
#endif
    ProfilerSubscopeHandle astar_scope = PROFILE_SUB_BEGIN("nav_find_path");
    nav_result_t result = nav_find_path(&query, &nav->path);
    PROFILE_SUB_END(astar_scope);
#if DEBUG_BUILD
    double t1 = time_now();
    nav_dynamic_occupancy_stats_t dyn_stats = {0};
    nav_dynamic_occupancy_get_last_stats(&dyn_stats);
#endif

    nav->world_gen = world_map_generation();
    nav->collision_gen = world_collision_generation();
    nav->repath_timer_sec = nav->repath_cooldown_sec;
    nav->stuck_timer_sec = 0.0f;
    nav->last_progress_x = cmp_pos[idx].x;
    nav->last_progress_y = cmp_pos[idx].y;
    nav->waypoint_index = 0;
    nav->astar_rebuild_bucket += 1u;

#if DEBUG_BUILD
    if (nav_intent_debug_logging_enabled()) {
        const char* scope = use_room_scope ? "scoped" : "global";
        const double ms = (t1 - t0) * 1000.0;
        char dextra[192] = "";
        if ((ecs_mask[idx] & CMP_MASK(CMP_NAV_PLAN)) && cmp_nav_plan[idx].route_valid) {
            const cmp_nav_plan_t* p = &cmp_nav_plan[idx];
            int step = p->strategic_step_index;
            int n = p->strategic_route.count;
            if (step + 1 < n) {
                int cid = p->strategic_route.steps[step + 1].connector_id;
                if (cid >= 0) {
                    char cbuf[120];
                    door_registry_format_connector(cid, cbuf, sizeof cbuf);
                    door_plan_record_t rec;
                    if (door_registry_get(cid, &rec)) {
                        snprintf(dextra, sizeof dextra, " toward=%s plan=%s",
                                 cbuf, door_registry_plan_state_str(rec.state));
                    } else {
                        snprintf(dextra, sizeof dextra, " toward=%s plan=?",
                                 cbuf);
                    }
                }
            }
        }
        const char* note = "";
        if (result == NAV_RESULT_UNREACHABLE) {
            note = (dyn_stats.valid && dyn_stats.blocker_count > 0)
                ? " note=no_route_dynamic_or_static"
                : " note=no_route_in_walk_mesh";
        } else if (result == NAV_RESULT_BUDGET_EXCEEDED) {
            note = " note=budget_exceeded";
        } else if (result == NAV_RESULT_INVALID_QUERY) {
            note = " note=invalid_query";
        }
        LOGC(LOGCAT_NAV, LOG_LVL_DEBUG,
             "astar %s scope=%s room=%d exit=%d start=(%.0f,%.0f) goal=(%.0f,%.0f) result=%s explored=%d points=%d t=%.2fms fails=%d dyn_candidates=%d dyn_blockers=%d dyn_stamps=%d%s%s",
             nav_intent_entity_label(idx),
             scope, nav->nav_room_id, nav->nav_exit_room_id,
             cmp_pos[idx].x, cmp_pos[idx].y,
             nav->goal_x, nav->goal_y,
             nav_result_str(result),
             nav->path.explored_nodes,
             nav->path.point_count,
             ms,
             nav->fail_count,
             dyn_stats.candidate_count,
             dyn_stats.blocker_count,
             dyn_stats.stamped_subtiles,
             note,
             dextra);
        if (result == NAV_RESULT_UNREACHABLE || result == NAV_RESULT_INVALID_QUERY
            || result == NAV_RESULT_BUDGET_EXCEEDED) {
            const cmp_nav_plan_t* p = NULL;
            if ((ecs_mask[idx] & CMP_MASK(CMP_NAV_PLAN)) != 0)
                p = &cmp_nav_plan[idx];
            const char* rs = (result == NAV_RESULT_UNREACHABLE)   ? "astar_unreachable"
                : (result == NAV_RESULT_INVALID_QUERY) ? "astar_invalid_query"
                                                       : "astar_budget";
            nav_plan_debug_log_area_context(
                rs, cmp_pos[idx].x, cmp_pos[idx].y, nav->goal_x, nav->goal_y, p);
            LOGC(LOGCAT_NAV, LOG_LVL_DEBUG,
                 "A* scope: nav_room_id=%d nav_exit_room_id=%d (scoped walk uses nav_walk_id + door-neighbors of nav_room)",
                 nav->nav_room_id, nav->nav_exit_room_id);
        }
    }
#endif

    if (result == NAV_RESULT_OK) {
        nav->status = NAV_INTENT_ACTIVE;
#if DEBUG_BUILD
        if (nav_intent_debug_logging_enabled()) {
            const char* ent_name = "(unnamed)";
            if ((ecs_mask[idx] & CMP_MASK(CMP_NAME)) && cmp_name[idx].name[0])
                ent_name = cmp_name[idx].name;
            LOGC(LOGCAT_NAV, LOG_LVL_DEBUG,
                 "astar_complete %s path ready: waypoint_idx=0 point_count=%d start=(%.1f,%.1f) goal=(%.1f,%.1f)",
                 ent_name,
                 nav->path.point_count,
                 cmp_pos[idx].x, cmp_pos[idx].y,
                 nav->goal_x, nav->goal_y);

            /* Log first few waypoints */
            if (nav->path.point_count > 0) {
                LOGC(LOGCAT_NAV, LOG_LVL_DEBUG, "astar_complete %s first 5 waypoints:", ent_name);
                for (int i = 0; i < nav->path.point_count && i < 5; ++i) {
                    const nav_point_t* p = &nav->path.points[i];
                    LOGC(LOGCAT_NAV, LOG_LVL_DEBUG, "  [%d]: (%.1f, %.1f)", i, p->x, p->y);
                }
                if (nav->path.point_count > 5) {
                    LOGC(LOGCAT_NAV, LOG_LVL_DEBUG, "  ... (%d more waypoints)", nav->path.point_count - 5);
                }
            }
        }
#endif
        PROFILE_SUB_END(rebuild_scope);
        return;
    }
    if (result == NAV_RESULT_ALREADY_THERE) {
        nav->status = NAV_INTENT_REACHED;
#if DEBUG_BUILD
        if (nav_intent_debug_logging_enabled()) {
            LOGC(LOGCAT_NAV, LOG_LVL_DEBUG,
                 "nav_intent %s reached goal immediately pos=(%.1f,%.1f) goal=(%.1f,%.1f)",
                 nav_intent_entity_label(idx),
                 cmp_pos[idx].x, cmp_pos[idx].y,
                 nav->goal_x, nav->goal_y);
        }
#endif
        PROFILE_SUB_END(rebuild_scope);
        return;
    }

    nav->status = NAV_INTENT_FAILED;
    nav->fail_count += 1;
#if DEBUG_BUILD
    if (nav_intent_debug_logging_enabled()) {
        LOGC(LOGCAT_NAV, LOG_LVL_DEBUG,
             "nav_intent %s rebuild failed result=%s fails=%d goal=(%.1f,%.1f) room=%d exit=%d",
             nav_intent_entity_label(idx),
             nav_result_str(result),
             nav->fail_count,
             nav->goal_x, nav->goal_y,
             nav->nav_room_id, nav->nav_exit_room_id);
    }
#endif
    PROFILE_SUB_END(rebuild_scope);
}

void sys_nav_intent_update(float dt)
{
    for (int idx = 0; idx < ECS_MAX_ENTITIES; ++idx) {
        if (!ecs_alive_idx(idx)) continue;
        const ComponentMask req = CMP_MASK(CMP_NAV_INTENT) | CMP_MASK(CMP_POS) | CMP_MASK(CMP_VEL);
        if ((ecs_mask[idx] & req) != req) continue;

        cmp_nav_intent_t* nav = &cmp_nav_intent[idx];
        nav->astar_rebuild_window_t += dt;
        while (nav->astar_rebuild_window_t >= 1.0f) {
            nav->astar_rebuilds_last_sec = nav->astar_rebuild_bucket;
            nav->astar_rebuild_bucket = 0;
            nav->astar_rebuild_window_t -= 1.0f;
        }

        if (nav->repath_timer_sec > 0.0f) {
            nav->repath_timer_sec -= dt;
            if (nav->repath_timer_sec < 0.0f) nav->repath_timer_sec = 0.0f;
        }

        if (nav->status == NAV_INTENT_NONE || nav->status == NAV_INTENT_REACHED || nav->status == NAV_INTENT_FAILED) {
            continue;
        }

        if (nav_reached_goal(idx, nav)) {
            nav->status = NAV_INTENT_REACHED;
            nav_stop(idx);
#if DEBUG_BUILD
            if (nav_intent_debug_logging_enabled()) {
                LOGC(LOGCAT_NAV, LOG_LVL_DEBUG,
                     "nav_intent %s reached goal pos=(%.1f,%.1f) goal=(%.1f,%.1f)",
                     nav_intent_entity_label(idx),
                     cmp_pos[idx].x, cmp_pos[idx].y,
                     nav->goal_x, nav->goal_y);
                LOGC(LOGCAT_NAV, LOG_LVL_DEBUG,
                     "nav_intent %s reached_goal_target=(%.1f,%.1f)",
                     nav_intent_entity_label(idx),
                     nav->goal_x, nav->goal_y);
            }
#endif
            continue;
        }

        if (nav->status == NAV_INTENT_ACTIVE) {
            const float dx = cmp_pos[idx].x - nav->last_progress_x;
            const float dy = cmp_pos[idx].y - nav->last_progress_y;
            if (dx * dx + dy * dy >= nav->progress_epsilon * nav->progress_epsilon) {
                nav->last_progress_x = cmp_pos[idx].x;
                nav->last_progress_y = cmp_pos[idx].y;
                nav->stuck_timer_sec = 0.0f;
            } else {
                nav->stuck_timer_sec += dt;
            }

            /* Keep rebuild policy simple and stable:
               world map reload invalidates paths immediately; runtime collision
               edits (e.g. door animation tiles) are handled by normal stuck/
               repath logic instead of forcing a rebuild every frame. */
            if (nav->world_gen != world_map_generation()) {
#if DEBUG_BUILD
                if (nav_intent_debug_logging_enabled()) {
                    LOGC(LOGCAT_NAV, LOG_LVL_DEBUG,
                         "repath %s reason=map_gen old=%u new=%u",
                         nav_intent_entity_label(idx),
                         nav->world_gen, world_map_generation());
                    const cmp_nav_plan_t* p = NULL;
                    if ((ecs_mask[idx] & CMP_MASK(CMP_NAV_PLAN)) != 0)
                        p = &cmp_nav_plan[idx];
                    nav_plan_debug_log_area_context(
                        "repath_map_gen",
                        cmp_pos[idx].x, cmp_pos[idx].y, nav->goal_x, nav->goal_y, p);
                }
#endif
                nav->status = NAV_INTENT_PENDING;
            } else if (nav->stuck_timer_sec >= nav->stuck_timeout_sec && nav->repath_timer_sec <= 0.0f) {
#if DEBUG_BUILD
                if (nav_intent_debug_logging_enabled()) {
                    LOGC(LOGCAT_NAV, LOG_LVL_DEBUG,
                         "repath %s reason=stuck timer=%.2f timeout=%.2f cooldown=%.2f",
                         nav_intent_entity_label(idx),
                         nav->stuck_timer_sec,
                         nav->stuck_timeout_sec,
                         nav->repath_timer_sec);
                    const cmp_nav_plan_t* p = NULL;
                    if ((ecs_mask[idx] & CMP_MASK(CMP_NAV_PLAN)) != 0)
                        p = &cmp_nav_plan[idx];
                    nav_plan_debug_log_area_context(
                        "repath_stuck",
                        cmp_pos[idx].x, cmp_pos[idx].y, nav->goal_x, nav->goal_y, p);
                }
#endif
                nav->status = NAV_INTENT_PENDING;
            }
        }

        if (nav->status == NAV_INTENT_PENDING) {
            ProfilerSubscopeHandle pending_scope = PROFILE_SUB_BEGIN("pending_rebuild");
            nav_rebuild_path(idx, nav);
            PROFILE_SUB_END(pending_scope);
        }
    }
}

void sys_nav_follow_path(float dt)
{
    const float DIRECTION_CHANGE_TIME = 0.04f;  /* 40ms hysteresis like player controller */

#if DEBUG_BUILD
    if (!g_nav_follow_last_room_init) {
        for (int i = 0; i < ECS_MAX_ENTITIES; ++i) {
            g_nav_follow_last_room[i] = ROOM_ID_INVALID;
        }
        g_nav_follow_last_room_init = true;
    }
#endif

    for (int idx = 0; idx < ECS_MAX_ENTITIES; ++idx) {
        if (!ecs_alive_idx(idx)) continue;
        const ComponentMask req = CMP_MASK(CMP_NAV_INTENT) | CMP_MASK(CMP_POS) | CMP_MASK(CMP_VEL);
        if ((ecs_mask[idx] & req) != req) continue;

        cmp_nav_intent_t* nav = &cmp_nav_intent[idx];
        cmp_velocity_t* vel = &cmp_vel[idx];
        if (nav->status != NAV_INTENT_ACTIVE) {
            nav_stop(idx);
#if DEBUG_BUILD
            g_nav_follow_last_room[idx] = ROOM_ID_INVALID;
#endif
            continue;
        }

#if DEBUG_BUILD
        const char* ent_name = "(unnamed)";
        if ((ecs_mask[idx] & CMP_MASK(CMP_NAME)) && cmp_name[idx].name[0])
            ent_name = cmp_name[idx].name;

        bool is_logging = nav_intent_debug_logging_enabled();
        const int current_room = world_areas_room_id_for_nav_walk(cmp_pos[idx].x, cmp_pos[idx].y);
        if (is_logging) {
            const int prev_room = g_nav_follow_last_room[idx];
            if (prev_room != current_room) {
                if (prev_room != ROOM_ID_INVALID) {
                    LOGC(LOGCAT_NAV, LOG_LVL_DEBUG,
                         "follow %s room_transition room%d -> room%d pos=(%.1f,%.1f)",
                         ent_name, prev_room, current_room, cmp_pos[idx].x, cmp_pos[idx].y);
                } else {
                    LOGC(LOGCAT_NAV, LOG_LVL_DEBUG,
                         "follow %s room_start room%d pos=(%.1f,%.1f)",
                         ent_name, current_room, cmp_pos[idx].x, cmp_pos[idx].y);
                }
            }
        }
        g_nav_follow_last_room[idx] = current_room;

        if (is_logging && nav->waypoint_index == 0) {
            LOGC(LOGCAT_NAV, LOG_LVL_DEBUG,
                 "follow %s starting: waypoint_idx=0 point_count=%d pos=(%.1f,%.1f) move_speed=%.1f",
                 ent_name,
                 nav->path.point_count,
                 cmp_pos[idx].x, cmp_pos[idx].y,
                 nav->move_speed);
        }
#endif

#if DEBUG_BUILD
        int start_waypoint_idx = nav->waypoint_index;
#endif
        while (nav->waypoint_index < nav->path.point_count) {
            nav_point_t waypoint = nav->path.points[nav->waypoint_index];
            const float dx = waypoint.x - cmp_pos[idx].x;
            const float dy = waypoint.y - cmp_pos[idx].y;
            const float dist2 = dx * dx + dy * dy;
            const float arrival_dist2 = 1.0f;

#if DEBUG_BUILD
            if (is_logging) {
                LOGC(LOGCAT_NAV, LOG_LVL_DEBUG,
                     "follow %s waypoint[%d]: pos=(%.1f,%.1f) entity_pos=(%.1f,%.1f) dist=%.1f %s",
                     ent_name,
                     nav->waypoint_index,
                     waypoint.x, waypoint.y,
                     cmp_pos[idx].x, cmp_pos[idx].y,
                     sqrtf(dist2),
                     (dist2 < arrival_dist2) ? "SKIP" : "TARGET");
            }
#endif

            if (dist2 >= arrival_dist2) break;
            nav->waypoint_index++;
        }

#if DEBUG_BUILD
        if (is_logging && start_waypoint_idx != nav->waypoint_index) {
            LOGC(LOGCAT_NAV, LOG_LVL_DEBUG,
                 "follow %s skipped %d waypoints (idx %d->%d)",
                 ent_name,
                 nav->waypoint_index - start_waypoint_idx,
                 start_waypoint_idx, nav->waypoint_index);
        }
#endif

        if (nav->waypoint_index >= nav->path.point_count) {
#if DEBUG_BUILD
            if (is_logging) {
                LOGC(LOGCAT_NAV, LOG_LVL_DEBUG,
                     "follow %s ran out of waypoints waypoint_idx=%d point_count=%d pos=(%.1f,%.1f) goal=(%.1f,%.1f)",
                     ent_name,
                     nav->waypoint_index, nav->path.point_count,
                     cmp_pos[idx].x, cmp_pos[idx].y,
                     nav->goal_x, nav->goal_y);
            }
#endif
            nav->status = nav_reached_goal(idx, nav) ? NAV_INTENT_REACHED : NAV_INTENT_FAILED;
            nav_stop(idx);
#if DEBUG_BUILD
            if (is_logging) {
                LOGC(LOGCAT_NAV, LOG_LVL_DEBUG,
                     "nav_intent %s %s after waypoint exhaustion pos=(%.1f,%.1f) goal=(%.1f,%.1f) waypoint_idx=%d point_count=%d",
                     ent_name,
                     nav->status == NAV_INTENT_REACHED ? "reached goal" : "failed goal",
                     cmp_pos[idx].x, cmp_pos[idx].y,
                     nav->goal_x, nav->goal_y,
                     nav->waypoint_index, nav->path.point_count);
                if (nav->status == NAV_INTENT_REACHED) {
                    LOGC(LOGCAT_NAV, LOG_LVL_DEBUG,
                         "nav_intent %s reached_goal_target=(%.1f,%.1f)",
                         ent_name,
                         nav->goal_x, nav->goal_y);
                }
            }
#endif
            continue;
        }

        nav_point_t waypoint = nav->path.points[nav->waypoint_index];
        const float dx = waypoint.x - cmp_pos[idx].x;
        const float dy = waypoint.y - cmp_pos[idx].y;
        const float dist2 = dx * dx + dy * dy;
        if (dist2 <= 0.0001f || nav->move_speed <= 0.0f) {
            nav_stop(idx);
            continue;
        }

        const float dist = sqrtf(dist2);
        const float step = nav->move_speed * dt;
        if (dt > 0.0f && step >= dist) {
            vel->x = dx / dt;
            vel->y = dy / dt;
        } else {
            float move_x = dx / dist;
            float move_y = dy / dist;
            snap_axis_to_eight_way(&move_x, &move_y);

            vel->x = move_x * nav->move_speed;
            vel->y = move_y * nav->move_speed;
        }

        /* Compute raw direction from movement velocity. */
        facing_t newRaw = dir_from_axis(vel->x, vel->y, vel->facing.facingDir);
        vel->facing.rawDir = newRaw;

        /* Apply candidate direction system with hysteresis (same as player controller) */
        if (newRaw == vel->facing.facingDir) {
            /* Direction hasn't changed, keep current state */
            vel->facing.candidateDir = vel->facing.facingDir;
            vel->facing.candidateTime = 0.0f;
        } else {
            /* Direction differs from current facing */
            if (newRaw == vel->facing.candidateDir) {
                /* Same candidate, accumulate time */
                vel->facing.candidateTime += dt;
            } else {
                /* New candidate direction */
                vel->facing.candidateDir = newRaw;
                vel->facing.candidateTime = dt;
            }

            /* Update facing only after threshold is met */
            if (vel->facing.candidateTime >= DIRECTION_CHANGE_TIME) {
                vel->facing.facingDir = vel->facing.candidateDir;
                vel->facing.candidateTime = 0.0f;
            }
        }

#if DEBUG_BUILD
        if (direction_test_get_logging()) {
            const char* ent_name = "(unnamed)";
            if ((ecs_mask[idx] & CMP_MASK(CMP_NAME)) && cmp_name[idx].name[0])
                ent_name = cmp_name[idx].name;
            const char* dir_str = "";
            switch (vel->facing.facingDir) {
                case DIR_NORTH:     dir_str = "NORTH"; break;
                case DIR_NORTHEAST: dir_str = "NE"; break;
                case DIR_EAST:      dir_str = "EAST"; break;
                case DIR_SOUTHEAST: dir_str = "SE"; break;
                case DIR_SOUTH:     dir_str = "SOUTH"; break;
                case DIR_SOUTHWEST: dir_str = "SW"; break;
                case DIR_WEST:      dir_str = "WEST"; break;
                case DIR_NORTHWEST: dir_str = "NW"; break;
                default:            dir_str = "?"; break;
            }
            LOGC(LOGCAT_AI, LOG_LVL_DEBUG,
                 "[direction] %s: facing=%s vel=(%.2f,%.2f) speed=%.2f",
                 ent_name, dir_str, vel->x, vel->y, nav->move_speed);
        }
#endif
    }
}

SYSTEMS_ADAPT_DT(sys_nav_intent_update_adapt, sys_nav_intent_update)
SYSTEMS_ADAPT_DT(sys_nav_follow_path_adapt, sys_nav_follow_path)
