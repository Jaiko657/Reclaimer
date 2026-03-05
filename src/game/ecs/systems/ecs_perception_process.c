#include "game/ecs/ecs_game.h"
#include "game/navigation/location_point.h"
#include "game/ai/ai_debug.h"
#include "game/debug/debug_handle_ref.h"

#include "engine/app/engine_scheduler/engine_scheduler.h"
#include "engine/ecs/ecs_core.h"
#include "engine/world/world_areas.h"
#include "game/doors/door_registry.h"
#include "game/perception/perception_debug.h"
#include "game/awareness_indicator/awareness_indicator.h"

#include <math.h>

#if DEBUG_BUILD
static const char* perception_event_name(perception_event_type_t type)
{
    switch (type) {
        case PERCEPT_EVENT_SOUND_NOISE:       return "sound_noise";
        case PERCEPT_EVENT_SOUND_DOOR:        return "sound_door";
        case PERCEPT_EVENT_SIGHT_TARGET_SEEN: return "sight_seen";
        case PERCEPT_EVENT_SIGHT_TARGET_LOST: return "sight_lost";
        case PERCEPT_EVENT_ALLY_REPORT:       return "ally_report";
        default:                              return "none";
    }
}
#endif

/* ── Door traversal inference ─────────────────────────────────────────── */

static void infer_door_traversal(int idx, cmp_ai_facts_t* facts,
                                 float ai_x, float ai_y,
                                 float last_seen_x, float last_seen_y)
{
#if !DEBUG_BUILD
    (void)idx;
#endif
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

    facts->target       = location_point_room(far_room, tx, ty);
    facts->target_valid = true;

    PERCEPTION_LOG(PERCEPTION_LOG_PROCESS,
                   "perception/processor: [%d] inferred traversal via door %d -> room %d "
                   "target=(%.0f,%.0f)\n",
                   idx, best_idx, far_room, tx, ty);
}

/* ── Process a single perception event for an entity ─────────────────── */

static void apply_sight_seen(int idx, cmp_ai_facts_t* facts,
                             const perception_sight_seen_event_t* ev)
{
#if !DEBUG_BUILD
    (void)idx;
#endif
    bool changed = !facts->can_see_target;
    facts->can_see_target = true;
    facts->seen_target    = ev->subject;
    facts->last_seen_loc  = ev->location;

    if (changed) {
        AI_LOG(AI_LOG_FACT_CHANGES, "[%d] can_see_target=true", idx);
    }

    int target_room = (int)location_area_room_for_graph(&ev->location.area);
    if (target_room >= 0) {
        facts->target       = ev->location;
        facts->target_valid = location_point_strategic_valid(&ev->location);
    }
}

static void apply_sight_lost(int idx, cmp_ai_facts_t* facts,
                             const perception_sight_lost_event_t* ev)
{
    bool changed = facts->can_see_target;
    facts->can_see_target = false;

    if (changed) {
        AI_LOG(AI_LOG_FACT_CHANGES, "[%d] can_see_target=false", idx);
    }

    float last_x = ev->last_location.has_position
        ? ev->last_location.x
        : facts->last_seen_loc.x;
    float last_y = ev->last_location.has_position
        ? ev->last_location.y
        : facts->last_seen_loc.y;

    infer_door_traversal(idx, facts,
                         cmp_pos[idx].x, cmp_pos[idx].y,
                         last_x, last_y);
}

/* Sound and ally report: write a signal for the arbitrator; do NOT write ai->state. */
static bool apply_sound(int idx, cmp_ai_facts_t* facts,
                        const location_point_t* location)
{
#if !DEBUG_BUILD
    (void)idx;
#endif
    if (!location_point_strategic_valid(location)) return false;

    bool changed_target = !facts->target_valid;
    facts->target       = *location;
    facts->target_valid = true;
    facts->seen_timer   = 0.0f;

    if (changed_target) {
        AI_LOG(AI_LOG_FACT_CHANGES, "[%d] target_valid=true (sound)", idx);
    }

    /* Signal the arbitrator (prio 61) to decide whether this should interrupt. */
    facts->sound_interrupt_pending = true;
    facts->sound_interrupt_loc     = *location;
    return true;
}

static bool apply_ally_report(int idx, cmp_ai_facts_t* facts,
                              const perception_ally_report_event_t* ev)
{
#if !DEBUG_BUILD
    (void)idx;
#endif
    if (!location_point_strategic_valid(&ev->location)) return false;

    bool changed_target = !facts->target_valid;
    facts->target       = ev->location;
    facts->target_valid = true;
    facts->seen_timer   = 0.0f;

    if (changed_target) {
        char reporter_ref[128] = {0};
        char subject_ref[128] = {0};
        debug_handle_ref_format(ev->reporter, reporter_ref, sizeof(reporter_ref));
        debug_handle_ref_format(ev->subject, subject_ref, sizeof(subject_ref));
        AI_LOG(AI_LOG_FACT_CHANGES,
               "[%d] target_valid=true (ally_report reporter=%s subject=%s)",
               idx, reporter_ref, subject_ref);
    }

    facts->ally_report_pending   = true;
    facts->ally_report_reporter  = ev->reporter;
    facts->ally_report_subject   = ev->subject;
    facts->ally_report_loc       = ev->location;
    return true;
}

/* Mech already committed to combat / pursuit — ignore redundant drone→base ally pings. */
static bool mech_discard_ally_report_while_engaged(int idx)
{
    if ((ecs_mask[idx] & CMP_MASK(CMP_AI_ROLE)) == 0)
        return false;
    if (cmp_ai_role[idx].role != AI_ROLE_MECH)
        return false;

    if (cmp_ai_state[idx].state == AI_STATE_ENGAGED)
        return true;

    if ((ecs_mask[idx] & CMP_MASK(CMP_AI_TASK)) != 0
        && cmp_ai_task[idx].type != AI_TASK_IDLE) {
        return true;
    }
    return false;
}

/* ── System main loop ─────────────────────────────────────────────────── */

static void sys_perception_process_impl(float dt)
{
    (void)dt;

    for (int idx = 0; idx < ECS_MAX_ENTITIES; ++idx) {
        if (!ecs_alive_idx(idx)) continue;
        const ComponentMask req = CMP_MASK(CMP_PERCEPTION_INBOX)
                                | CMP_MASK(CMP_AI_STATE)
                                | CMP_MASK(CMP_AI_FACTS);
        if ((ecs_mask[idx] & req) != req) continue;

        cmp_ai_facts_t* facts = &cmp_ai_facts[idx];
        char listener_ref[128] = {0};
        debug_handle_ref_format(handle_from_index(idx), listener_ref, sizeof(listener_ref));
        perception_event_t ev;

        while (cmp_perception_inbox_pop(idx, &ev)) {
            if (ev.type == PERCEPT_EVENT_ALLY_REPORT && mech_discard_ally_report_while_engaged(idx))
                continue;

            if (ev.type == PERCEPT_EVENT_ALLY_REPORT) {
                char reporter_ref[128] = {0};
                char subject_ref[128] = {0};
                debug_handle_ref_format(ev.ally_report.reporter, reporter_ref, sizeof(reporter_ref));
                debug_handle_ref_format(ev.ally_report.subject, subject_ref, sizeof(subject_ref));
                PERCEPTION_LOG(
                    PERCEPTION_LOG_PROCESS,
                    "perception/processor: listener=%s consume entity_inbox event=%s "
                    "reporter=%s subject=%s pre_state=%d\n",
                    listener_ref, perception_event_name(ev.type),
                    reporter_ref, subject_ref, (int)cmp_ai_state[idx].state);
            } else {
                PERCEPTION_LOG(
                    PERCEPTION_LOG_PROCESS,
                    "perception/processor: listener=%s consume entity_inbox event=%s pre_state=%d\n",
                    listener_ref, perception_event_name(ev.type), (int)cmp_ai_state[idx].state);
            }
            switch (ev.type) {
                case PERCEPT_EVENT_SIGHT_TARGET_SEEN:
                    apply_sight_seen(idx, facts, &ev.sight_seen);
                    break;

                case PERCEPT_EVENT_SIGHT_TARGET_LOST:
                    apply_sight_lost(idx, facts, &ev.sight_lost);
                    break;

                case PERCEPT_EVENT_SOUND_NOISE:
                    if (apply_sound(idx, facts, &ev.sound_noise.location)) {
                        awareness_indicator_push_sound_heard(handle_from_index(idx));
                    }
                    break;

                case PERCEPT_EVENT_SOUND_DOOR:
                    if (apply_sound(idx, facts, &ev.sound_door.location)) {
                        awareness_indicator_push_sound_heard(handle_from_index(idx));
                    }
                    break;

                case PERCEPT_EVENT_ALLY_REPORT:
                    (void)apply_ally_report(idx, facts, &ev.ally_report);
                    break;

                default:
                    break;
            }
#if DEBUG_BUILD
            int target_room = (int)location_area_room_for_graph(&facts->target.area);
            PERCEPTION_LOG(PERCEPTION_LOG_PROCESS,
                           "perception/processor: listener=%s post_state=%d target_valid=%d target_room=%d\n",
                           listener_ref, (int)cmp_ai_state[idx].state,
                           facts->target_valid ? 1 : 0, target_room);
#endif
        }
    }
}

void sys_perception_process(float dt)
{
    sys_perception_process_impl(dt);
}

SYSTEMS_ADAPT_DT(sys_perception_process_adapt, sys_perception_process)
