#include "game/ecs/ecs_game.h"
#include "game/navigation/location_point.h"

#include "engine/app/engine_scheduler/engine_scheduler.h"
#include "engine/ecs/ecs_core.h"
#include "game/ecs/helpers/ecs_player_helpers.h"

#include "engine/world/world_query.h"
#include "engine/world/world_areas.h"
#include "game/doors/door_registry.h"

#include <math.h>
#include <stdio.h>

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
#if DEBUG_BUILD
            if (ai_debug_get_logging()) {
                printf("  sight: %s door %d (rooms %d<->%d) blocks sight\n",
                       ai_sight_label(idx), i, d->room_a, d->room_b);
            }
#endif
            return true;
        }
    }
    return false;
}

/* ── Door traversal inference ────────────────────────────────────────── */

/* On the frame LOS is lost, check whether the player's last-seen position
   was near a door adjacent to the AI's room.  If so, infer the player went
   through that door and update the pursuit target to the far room. */
static void infer_door_traversal(int idx, cmp_ai_state_t* ai,
                                 float ai_x, float ai_y)
{
    (void)idx;
    const world_areas_t* areas = world_areas_get();
    if (!areas) return;

    /* Get AI's current room using location union */
    location_area_t ai_loc = world_areas_location_at_point(ai_x, ai_y);
    int ai_room = -1;
    if (ai_loc.type == LOCATION_AREA_TYPE_ROOM && ai_loc.room.room_id >= 0) {
        ai_room = (int)ai_loc.room.room_id;
    } else if (ai_loc.type == LOCATION_AREA_TYPE_DOOR) {
        /* If in door, use room_a as starting point for neighbor search */
        ai_room = (int)ai_loc.door.room_a;
    }
    if (ai_room < 0) return;

    float best_d2 = 48.0f * 48.0f;
    int   best_idx = -1;

    for (int i = 0; i < areas->door_count; ++i) {
        const area_door_t* d = &areas->doors[i];
        if (d->room_a != ai_room && d->room_b != ai_room) continue;

        float cx = d->rect_x + d->rect_w * 0.5f;
        float cy = d->rect_y + d->rect_h * 0.5f;
        float dx = ai->last_seen_x - cx;
        float dy = ai->last_seen_y - cy;
        float d2 = dx * dx + dy * dy;
        if (d2 < best_d2) { best_d2 = d2; best_idx = i; }
    }

    if (best_idx < 0) {
#if DEBUG_BUILD
        if (ai_debug_get_logging()) {
            printf("  sight: %s LOS lost, no nearby door for inference "
                   "(last_seen=%.0f,%.0f ai_room=%d ai_loc=%s)\n",
                   ai_sight_label(idx),
                   ai->last_seen_x, ai->last_seen_y, ai_room,
                   (ai_loc.type == LOCATION_AREA_TYPE_ROOM) ? "room" : "door");
        }
#endif
        return;
    }

    const area_door_t* door = &areas->doors[best_idx];
    int far_room = (door->room_a == ai_room) ? (int)door->room_b : (int)door->room_a;
    if (far_room < 0) return;

    float tx, ty;
    if (!door_registry_connector_room_point(best_idx, far_room, &tx, &ty)) {
        tx = door->rect_x + door->rect_w * 0.5f;
        ty = door->rect_y + door->rect_h * 0.5f;
    }

    ai->target       = location_point_room(far_room, tx, ty);
    ai->target_valid = true;

#if DEBUG_BUILD
    if (ai_debug_get_logging()) {
        printf("  sight: %s inferred traversal via door %d -> room %d "
               "target=(%.0f,%.0f)\n",
               ai_sight_label(idx), best_idx, far_room, tx, ty);
    }
#endif
}

/* ── Main sight system ──────────────────────────────────────────────── */

void sys_ai_sight_impl(float dt)
{
    static const float k_ai_sight_fov_grace_sec = 0.4f;
    ecs_entity_t player = ecs_find_player();
    const int player_idx = ent_index_checked(player);

    for (int idx = 0; idx < ECS_MAX_ENTITIES; ++idx) {
        if (!ecs_alive_idx(idx)) continue;
        const ComponentMask req = CMP_MASK(CMP_AI_SIGHT) | CMP_MASK(CMP_AI_STATE) | CMP_MASK(CMP_POS);
        if ((ecs_mask[idx] & req) != req) continue;

        cmp_ai_sight_t* sight = &cmp_ai_sight[idx];
        cmp_ai_state_t* ai    = &cmp_ai_state[idx];

        const bool was_visible = ai->can_see_player;
        if (ai->sight_grace_timer > 0.0f) {
            ai->sight_grace_timer -= dt;
            if (ai->sight_grace_timer < 0.0f) ai->sight_grace_timer = 0.0f;
        }

        bool  player_visible = false;
        float player_x = 0.0f;
        float player_y = 0.0f;

        if (player_idx >= 0 && idx != player_idx &&
            (ecs_mask[player_idx] & CMP_MASK(CMP_POS))) {

            player_x = cmp_pos[player_idx].x;
            player_y = cmp_pos[player_idx].y;

            const float dx    = player_x - cmp_pos[idx].x;
            const float dy    = player_y - cmp_pos[idx].y;
            const float range = sight->sight_range;
            const bool in_range = (range <= 0.0f) ||
                                  (dx * dx + dy * dy <= range * range);
            const bool in_fov = sight_in_fov(idx, player_x, player_y) ||
                                (ai->sight_grace_timer > 0.0f);

            float hx = 0.0f, hy = 0.0f;
            if (ecs_mask[idx] & CMP_MASK(CMP_COL)) {
                hx = cmp_col[idx].hx;
                hy = cmp_col[idx].hy;
            }

            /* Step 1: geometry LOS (walls / collision subtiles) */
            bool geometry_clear = in_range && in_fov && world_has_line_of_sight(
                cmp_pos[idx].x, cmp_pos[idx].y,
                player_x, player_y, range, hx, hy);

            /* Step 2: a closed door blocks sight the same way a wall does */
            bool sight_clear = geometry_clear &&
                !closed_door_blocks_sight(idx,
                                          cmp_pos[idx].x, cmp_pos[idx].y,
                                          player_x, player_y);

            /* Step 3: room_chase check (if enabled, only pursue if in connected rooms/doors) */
            player_visible = sight_clear;
            if (player_visible && sight->room_chase) {
                location_area_t ai_loc = world_areas_location_at_point(cmp_pos[idx].x, cmp_pos[idx].y);
                location_area_t player_loc = world_areas_location_at_point(player_x, player_y);

                bool same_location = false;
                /* Both in same room */
                if (ai_loc.type == LOCATION_AREA_TYPE_ROOM && player_loc.type == LOCATION_AREA_TYPE_ROOM) {
                    same_location = (ai_loc.room.room_id == player_loc.room.room_id);
                }
                /* Both in same door */
                else if (ai_loc.type == LOCATION_AREA_TYPE_DOOR && player_loc.type == LOCATION_AREA_TYPE_DOOR) {
                    same_location = (ai_loc.door.room_a == player_loc.door.room_a &&
                                    ai_loc.door.room_b == player_loc.door.room_b);
                }
                /* AI in room, player in adjacent door (or vice versa) */
                else if (ai_loc.type == LOCATION_AREA_TYPE_ROOM && player_loc.type == LOCATION_AREA_TYPE_DOOR) {
                    same_location = (ai_loc.room.room_id == player_loc.door.room_a ||
                                    ai_loc.room.room_id == player_loc.door.room_b);
                }
                else if (ai_loc.type == LOCATION_AREA_TYPE_DOOR && player_loc.type == LOCATION_AREA_TYPE_ROOM) {
                    same_location = (player_loc.room.room_id == ai_loc.door.room_a ||
                                    player_loc.room.room_id == ai_loc.door.room_b);
                }

                player_visible = same_location;
            }
        }

        ai->can_see_player = player_visible;

        if (player_visible) {
            ai->sight_grace_timer = k_ai_sight_fov_grace_sec;
            /* Resolve player location to a room for navigation */
            int player_room = -1;
            location_area_t player_loc = world_areas_location_at_point(player_x, player_y);

            if (player_loc.type == LOCATION_AREA_TYPE_ROOM && player_loc.room.room_id >= 0) {
                player_room = (int)player_loc.room.room_id;
            } else if (player_loc.type == LOCATION_AREA_TYPE_DOOR) {
                /* Player is in a door threshold. Resolve to the far room from AI's perspective. */
                location_area_t ai_loc = world_areas_location_at_point(cmp_pos[idx].x, cmp_pos[idx].y);
                int ai_room = (ai_loc.type == LOCATION_AREA_TYPE_ROOM && ai_loc.room.room_id >= 0)
                    ? (int)ai_loc.room.room_id
                    : -1;
                player_room = (ai_room == player_loc.door.room_a)
                    ? (int)player_loc.door.room_b
                    : (int)player_loc.door.room_a;
            }

            ai->last_seen_x    = player_x;
            ai->last_seen_y    = player_y;
            ai->last_seen_room = player_room;
            if (player_room >= 0)
                cmp_ai_state_set_target(handle_from_index(idx),
                                        location_point_from_world(player_x, player_y));

#if DEBUG_BUILD
            if (!was_visible && ai_debug_get_logging()) {
                printf("sight: %s LOS gained, player_room=%d "
                       "player=(%.0f,%.0f)\n",
                       ai_sight_label(idx), player_room,
                       player_x, player_y);
            }
#endif
        } else if (was_visible) {
            /* Player just disappeared — if they were near a door, infer
               they went through it and target the far room. */
#if DEBUG_BUILD
            if (ai_debug_get_logging()) {
                printf("sight: %s LOS lost, last_seen=(%.0f,%.0f) "
                       "last_seen_room=%d\n",
                       ai_sight_label(idx),
                       ai->last_seen_x, ai->last_seen_y,
                       ai->last_seen_room);
            }
#endif
            infer_door_traversal(idx, ai, cmp_pos[idx].x, cmp_pos[idx].y);
        }
    }
}

SYSTEMS_ADAPT_DT(sys_ai_sight_adapt, sys_ai_sight_impl)
