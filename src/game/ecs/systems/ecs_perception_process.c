#include "game/ecs/ecs_game.h"
#include "game/navigation/location_point.h"

#include "engine/app/engine_scheduler/engine_scheduler.h"
#include "engine/ecs/ecs_core.h"
#include "engine/world/world_areas.h"
#include "game/doors/door_registry.h"
#include "game/perception/perception_debug.h"

#include <math.h>

#if DEBUG_BUILD
static const char* perception_event_name(perception_event_type_t type)
{
    switch (type) {
        case PERCEPT_EVENT_SOUND_NOISE:       return "sound_noise";
        case PERCEPT_EVENT_SOUND_DOOR:        return "sound_door";
        case PERCEPT_EVENT_SIGHT_TARGET_SEEN: return "sight_seen";
        case PERCEPT_EVENT_SIGHT_TARGET_LOST: return "sight_lost";
        default:                              return "none";
    }
}
#endif

/* ── Door traversal inference (moved from ecs_ai_sight.c) ─────────────── */

/* On the frame LOS is lost, check whether the player's last-seen position
   was near a door adjacent to the AI's room.  If so, infer the player went
   through that door and update the pursuit target to the far room. */
static void infer_door_traversal(int idx, cmp_ai_state_t* ai,
                                 float ai_x, float ai_y,
                                 float last_seen_x, float last_seen_y)
{
    const world_areas_t* areas = world_areas_get();
    if (!areas) return;

    location_area_t ai_loc = world_areas_location_at_point(ai_x, ai_y);
    int ai_room = -1;
    if (ai_loc.type == LOCATION_AREA_TYPE_ROOM && ai_loc.room.room_id >= 0) {
        ai_room = (int)ai_loc.room.room_id;
    } else if (ai_loc.type == LOCATION_AREA_TYPE_DOOR) {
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
        float dx = last_seen_x - cx;
        float dy = last_seen_y - cy;
        float d2 = dx * dx + dy * dy;
        if (d2 < best_d2) { best_d2 = d2; best_idx = i; }
    }

    if (best_idx < 0) {
        PERCEPTION_LOG(PERCEPTION_LOG_PROCESS,
                       "perception/processor: [%d] LOS lost, no nearby door for inference "
                       "(last_seen=%.0f,%.0f ai_room=%d ai_loc=%s)\n",
                       idx,
                       last_seen_x, last_seen_y, ai_room,
                       (ai_loc.type == LOCATION_AREA_TYPE_ROOM) ? "room" : "door");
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

    PERCEPTION_LOG(PERCEPTION_LOG_PROCESS,
                   "perception/processor: [%d] inferred traversal via door %d -> room %d "
                   "target=(%.0f,%.0f)\n",
                   idx, best_idx, far_room, tx, ty);
}

/* ── Process a single perception event for an entity ─────────────────── */

static void apply_sight_seen(int idx, cmp_ai_state_t* ai,
                             const perception_sight_seen_event_t* ev)
{
    (void)idx;
    float px, py;
    if (!location_point_resolve_for_nav(&ev->location, &px, &py)) {
        px = ev->location.x;
        py = ev->location.y;
    }

    int player_room = (int)location_area_room_for_graph(&ev->location.area);

    ai->can_see_player = true;
    ai->last_seen_x    = px;
    ai->last_seen_y    = py;
    ai->last_seen_room = player_room;

    if (player_room >= 0) {
        ai->target       = ev->location;
        ai->target_valid = location_point_strategic_valid(&ev->location);
        ai->search_goal_active = false;
        ai->search_point_index = 0;
    }
}

static void apply_sight_lost(int idx, cmp_ai_state_t* ai,
                             const perception_sight_lost_event_t* ev)
{
    ai->can_see_player = false;

    float last_x = ev->last_location.has_position
        ? ev->last_location.x
        : ai->last_seen_x;
    float last_y = ev->last_location.has_position
        ? ev->last_location.y
        : ai->last_seen_y;

    infer_door_traversal(idx, ai,
                         cmp_pos[idx].x, cmp_pos[idx].y,
                         last_x, last_y);
}

static void apply_sound(int idx, cmp_ai_state_t* ai,
                        const location_point_t* location)
{
    (void)idx;
    if (!location_point_strategic_valid(location)) return;

    ai->target       = *location;
    ai->target_valid = true;
    ai->search_goal_active  = false;
    ai->patrol_goal_active  = false;
    ai->seen_timer          = 0.0f;
    ai->investigate_timeout = 120.0f;

    ai->prev_state  = ai->state;
    ai->state       = AI_STATE_INVESTIGATING;
    ai->state_timer = 0.0f;
}

/* ── System main loop ─────────────────────────────────────────────────── */

static void sys_perception_process_impl(float dt)
{
    (void)dt;

    for (int idx = 0; idx < ECS_MAX_ENTITIES; ++idx) {
        if (!ecs_alive_idx(idx)) continue;
        const ComponentMask req = CMP_MASK(CMP_PERCEPTION_INBOX) | CMP_MASK(CMP_AI_STATE);
        if ((ecs_mask[idx] & req) != req) continue;

        cmp_ai_state_t* ai = &cmp_ai_state[idx];
        perception_event_t ev;

        while (cmp_perception_inbox_pop(idx, &ev)) {
            PERCEPTION_LOG(PERCEPTION_LOG_PROCESS,
                           "perception/processor: listener=%d consume entity_inbox event=%s pre_state=%d\n",
                           idx, perception_event_name(ev.type), (int)ai->state);
            switch (ev.type) {
                case PERCEPT_EVENT_SIGHT_TARGET_SEEN:
                    apply_sight_seen(idx, ai, &ev.sight_seen);
                    break;

                case PERCEPT_EVENT_SIGHT_TARGET_LOST:
                    apply_sight_lost(idx, ai, &ev.sight_lost);
                    break;

                case PERCEPT_EVENT_SOUND_NOISE:
                    if (ai->state != AI_STATE_ENGAGED)
                        apply_sound(idx, ai, &ev.sound_noise.location);
                    break;

                case PERCEPT_EVENT_SOUND_DOOR:
                    if (ai->state != AI_STATE_ENGAGED)
                        apply_sound(idx, ai, &ev.sound_door.location);
                    break;

                default:
                    break;
            }
            int target_room = (int)location_area_room_for_graph(&ai->target.area);
            PERCEPTION_LOG(PERCEPTION_LOG_PROCESS,
                           "perception/processor: listener=%d post_state=%d target_valid=%d target_room=%d\n",
                           idx, (int)ai->state, ai->target_valid ? 1 : 0, target_room);
        }
    }
}

SYSTEMS_ADAPT_DT(sys_perception_process_adapt, sys_perception_process_impl)
