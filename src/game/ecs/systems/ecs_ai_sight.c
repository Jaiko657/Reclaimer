#include "game/ecs/ecs_game.h"
#include "game/navigation/location_point.h"

#include "engine/app/engine_scheduler/engine_scheduler.h"
#include "engine/ecs/ecs_core.h"
#include "game/ecs/helpers/ecs_player_helpers.h"

#include "engine/world/world_query.h"
#include "engine/world/world_areas.h"
#include "game/doors/door_registry.h"
#include "game/perception/perception_debug.h"

#include <math.h>

/* ── Helpers ─────────────────────────────────────────────────────────── */

static void facing_to_vector(facing_t dir, float* out_x, float* out_y)
{
    static const float k_diag = 0.7071067811865475f;
    static const float k_dx[] = {
        0.0f,   k_diag, 1.0f,  k_diag,  0.0f,  -k_diag, -1.0f, -k_diag
    };
    static const float k_dy[] = {
        -1.0f, -k_diag, 0.0f,  k_diag,  1.0f,   k_diag,  0.0f, -k_diag
    };

    int idx = (int)dir;
    if (idx < 0 || idx >= (int)(sizeof(k_dx) / sizeof(k_dx[0]))) {
        idx = DIR_EAST;
    }
    if (out_x) *out_x = k_dx[idx];
    if (out_y) *out_y = k_dy[idx];
}

static bool sight_in_fov(int idx, float target_x, float target_y)
{
    const float fov = cmp_ai_sight[idx].sight_fov_deg;
    if (fov >= 359.5f) return true;
    if (fov <= 0.0f) return false;

    if ((ecs_mask[idx] & CMP_MASK(CMP_VEL)) == 0) return true;

    float fx = 0.0f, fy = 0.0f;
    facing_to_vector(cmp_vel[idx].facing.facingDir, &fx, &fy);

    float dx = target_x - cmp_pos[idx].x;
    float dy = target_y - cmp_pos[idx].y;
    float d2 = dx * dx + dy * dy;
    if (d2 <= 1e-6f) return true;

    float inv = 1.0f / sqrtf(d2);
    dx *= inv;
    dy *= inv;

    float dot = fx * dx + fy * dy;
    float cos_half = cosf((fov * 0.5f) * (3.14159265358979323846f / 180.0f));
    return dot >= cos_half;
}

#if DEBUG_BUILD
static const char* ai_sight_label(int idx)
{
    if ((ecs_mask[idx] & CMP_MASK(CMP_NAME)) && cmp_name[idx].name[0])
        return cmp_name[idx].name;
    return "(unnamed)";
}
#endif

/* ── Line-segment vs AABB (Liang-Barsky) ─────────────────────────────── */

static bool line_crosses_rect(float x0, float y0, float x1, float y1,
                               float rx, float ry, float rw, float rh)
{
    float dx = x1 - x0;
    float dy = y1 - y0;
    float tmin = 0.0f;
    float tmax = 1.0f;

    if (fabsf(dx) < 1e-6f) {
        if (x0 < rx || x0 > rx + rw) return false;
    } else {
        float t1 = (rx - x0) / dx;
        float t2 = (rx + rw - x0) / dx;
        if (t1 > t2) { float tmp = t1; t1 = t2; t2 = tmp; }
        if (t1 > tmin) tmin = t1;
        if (t2 < tmax) tmax = t2;
        if (tmin > tmax) return false;
    }

    if (fabsf(dy) < 1e-6f) {
        if (y0 < ry || y0 > ry + rh) return false;
    } else {
        float t1 = (ry - y0) / dy;
        float t2 = (ry + rh - y0) / dy;
        if (t1 > t2) { float tmp = t1; t1 = t2; t2 = tmp; }
        if (t1 > tmin) tmin = t1;
        if (t2 < tmax) tmax = t2;
        if (tmin > tmax) return false;
    }

    return true;
}

/* ── Door-aware sight ────────────────────────────────────────────────── */

/* A closed door blocks sight exactly like a wall: if the line from the
   observer to the target crosses the door rectangle, sight is blocked. */
static bool closed_door_blocks_sight(int idx,
                                     float x0, float y0, float x1, float y1)
{
    (void)idx;
    if (!door_registry_ready()) return false;
    const world_areas_t* areas = world_areas_get();
    if (!areas) return false;

    for (int i = 0; i < areas->door_count; ++i) {
        door_plan_record_t rec;
        if (!door_registry_get(i, &rec)) continue;
        if (rec.state == DOOR_PLAN_OPEN) continue;

        const area_door_t* d = &areas->doors[i];
        if (line_crosses_rect(x0, y0, x1, y1,
                              d->rect_x, d->rect_y, d->rect_w, d->rect_h)) {
            PERCEPTION_LOG(PERCEPTION_LOG_SIGHT_EMIT,
                           "perception/sight: %s door %d (rooms %d<->%d) blocks sight\n",
                           ai_sight_label(idx), i, d->room_a, d->room_b);
            return true;
        }
    }
    return false;
}

/* ── Main sight system ──────────────────────────────────────────────── */

void sys_ai_sight_impl(float dt)
{
    static const float k_ai_sight_fov_grace_sec = 0.4f;

    for (int idx = 0; idx < ECS_MAX_ENTITIES; ++idx) {
        if (!ecs_alive_idx(idx)) continue;
        const ComponentMask req = CMP_MASK(CMP_AI_SIGHT) | CMP_MASK(CMP_AI_STATE)
                                | CMP_MASK(CMP_AI_FACTS)
                                | CMP_MASK(CMP_POS) | CMP_MASK(CMP_PERCEPTION_INBOX);
        if ((ecs_mask[idx] & req) != req) continue;
        if (ecs_empable_is_disabled_idx(idx)) continue;

        cmp_ai_sight_t* sight = &cmp_ai_sight[idx];
        cmp_ai_facts_t* facts = &cmp_ai_facts[idx];

        /* was_visible reads last frame's value — set by sys_perception_process */
        const bool was_visible = facts->sight.visible_now;
        if (sight->sight_grace_timer > 0.0f) {
            sight->sight_grace_timer -= dt;
            if (sight->sight_grace_timer < 0.0f) sight->sight_grace_timer = 0.0f;
        }

        bool target_visible = false;
        ecs_entity_t target_ent = ecs_null();
        float target_x = 0.0f;
        float target_y = 0.0f;

        /* Find first entity matching target_mask that's in range and LOS */
        for (int target_idx = 0; target_idx < ECS_MAX_ENTITIES; ++target_idx) {
            if (!ecs_alive_idx(target_idx) || target_idx == idx) continue;
            if ((ecs_mask[target_idx] & sight->target_mask) == 0) continue;
            if ((ecs_mask[target_idx] & CMP_MASK(CMP_POS)) == 0) continue;

            target_ent = handle_from_index(target_idx);
            target_x = cmp_pos[target_idx].x;
            target_y = cmp_pos[target_idx].y;

            const float dx    = target_x - cmp_pos[idx].x;
            const float dy    = target_y - cmp_pos[idx].y;
            const float range = sight->sight_range;
            const bool in_range = (range <= 0.0f) ||
                                  (dx * dx + dy * dy <= range * range);
            const bool in_fov = sight_in_fov(idx, target_x, target_y) ||
                                (sight->sight_grace_timer > 0.0f);

            float hx = 0.0f, hy = 0.0f;
            if (ecs_mask[idx] & CMP_MASK(CMP_COL)) {
                hx = cmp_col[idx].hx;
                hy = cmp_col[idx].hy;
            }

            /* Step 1: geometry LOS (walls / collision subtiles) */
            bool geometry_clear = in_range && in_fov && world_has_line_of_sight(
                cmp_pos[idx].x, cmp_pos[idx].y,
                target_x, target_y, range, hx, hy);

            /* Step 2: a closed door blocks sight the same way a wall does */
            bool sight_clear = geometry_clear &&
                !closed_door_blocks_sight(idx,
                                          cmp_pos[idx].x, cmp_pos[idx].y,
                                          target_x, target_y);

            /* Step 3: room_chase check (if enabled, only pursue if in connected rooms/doors) */
            target_visible = sight_clear;
            if (target_visible && sight->room_chase) {
                location_area_t ai_loc = world_areas_location_at_point(cmp_pos[idx].x, cmp_pos[idx].y);
                location_area_t target_loc = world_areas_location_at_point(target_x, target_y);

                bool same_location = false;
                /* Both in same room */
                if (ai_loc.type == LOCATION_AREA_TYPE_ROOM && target_loc.type == LOCATION_AREA_TYPE_ROOM) {
                    same_location = (ai_loc.room.room_id == target_loc.room.room_id);
                }
                /* Both in same door */
                else if (ai_loc.type == LOCATION_AREA_TYPE_DOOR && target_loc.type == LOCATION_AREA_TYPE_DOOR) {
                    same_location = (ai_loc.door.room_a == target_loc.door.room_a &&
                                    ai_loc.door.room_b == target_loc.door.room_b);
                }
                /* AI in room, target in adjacent door (or vice versa) */
                else if (ai_loc.type == LOCATION_AREA_TYPE_ROOM && target_loc.type == LOCATION_AREA_TYPE_DOOR) {
                    same_location = (ai_loc.room.room_id == target_loc.door.room_a ||
                                    ai_loc.room.room_id == target_loc.door.room_b);
                }
                else if (ai_loc.type == LOCATION_AREA_TYPE_DOOR && target_loc.type == LOCATION_AREA_TYPE_ROOM) {
                    same_location = (target_loc.room.room_id == ai_loc.door.room_a ||
                                    target_loc.room.room_id == ai_loc.door.room_b);
                }

                target_visible = same_location;
            }

            if (target_visible) break;
        }

        if (target_visible) {
            sight->sight_grace_timer = k_ai_sight_fov_grace_sec;

            location_point_t target_loc_pt = location_point_from_world(target_x, target_y);

            perception_event_t ev = {0};
            ev.sight_seen.type     = PERCEPT_EVENT_SIGHT_TARGET_SEEN;
            ev.sight_seen.subject  = target_ent;
            ev.sight_seen.location = target_loc_pt;
#if DEBUG_BUILD
            bool pushed = cmp_perception_inbox_push(idx, &ev);
            int target_room_for_log = (int)location_area_room_for_graph(&target_loc_pt.area);
            PERCEPTION_LOG(PERCEPTION_LOG_SIGHT_EMIT,
                           "perception/sight: emit seen listener=%d (%s) target_room=%d pushed=%d\n",
                           idx, ai_sight_label(idx), target_room_for_log, pushed ? 1 : 0);

            if (!was_visible) {
                int target_room = (int)location_area_room_for_graph(&target_loc_pt.area);
                PERCEPTION_LOG(PERCEPTION_LOG_SIGHT_EMIT,
                               "perception/sight: %s LOS gained, target_room=%d "
                               "target=(%.0f,%.0f)\n",
                               ai_sight_label(idx), target_room,
                               target_x, target_y);
            }
#else
            cmp_perception_inbox_push(idx, &ev);
#endif
        } else if (was_visible) {
            /* Target just disappeared — push a LOST event so process can infer door traversal */
            perception_event_t ev = {0};
            ev.sight_lost.type          = PERCEPT_EVENT_SIGHT_TARGET_LOST;
            ev.sight_lost.subject       = ecs_null();
            ev.sight_lost.last_location = facts->sight.last_seen_loc;
#if DEBUG_BUILD
            bool pushed = cmp_perception_inbox_push(idx, &ev);
            int last_room = (int)location_area_room_for_graph(&facts->sight.last_seen_loc.area);
            PERCEPTION_LOG(PERCEPTION_LOG_SIGHT_EMIT,
                           "perception/sight: emit lost listener=%d (%s) last_room=%d pushed=%d\n",
                           idx, ai_sight_label(idx), last_room, pushed ? 1 : 0);

            PERCEPTION_LOG(PERCEPTION_LOG_SIGHT_EMIT,
                           "perception/sight: %s LOS lost, last_seen=(%.0f,%.0f) "
                           "last_room=%d\n",
                           ai_sight_label(idx),
                           facts->sight.last_seen_loc.x, facts->sight.last_seen_loc.y,
                           last_room);
#else
            cmp_perception_inbox_push(idx, &ev);
#endif
        }
    }
}

SYSTEMS_ADAPT_DT(sys_ai_sight_adapt, sys_ai_sight_impl)
