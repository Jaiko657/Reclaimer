#include "game/ecs/ecs_game.h"
#include "game/services/navigation/location_point.h"
#include "game/debug/debug_handle_ref.h"

#include "engine/app/engine_scheduler/engine_scheduler.h"
#include "engine/core/logger/logger.h"
#include "engine/ecs/core/ecs_core.h"
#include "engine/world/world_areas.h"
#include "game/services/doors/door_registry.h"
#include "game/perception/perception_debug.h"
#include "game/awareness_indicator/awareness_indicator.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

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

static int location_room_id(const location_point_t* loc)
{
    if (!loc) return -1;
    return (int)location_area_room_for_graph(&loc->area);
}

static void perception_log_event_detail(int idx, int event_ordinal, int event_total,
                                        const perception_event_t* ev)
{
    if (!ev) return;

    switch (ev->type) {
        case PERCEPT_EVENT_SOUND_NOISE: {
            char source_ref[128] = {0};
            debug_handle_ref_format(ev->sound_noise.source_entity, source_ref, sizeof(source_ref));
            LOGC(LOGCAT(PERCEPTION_PROCESS), LOG_LVL_DEBUG,
                 "perception/process/events: listener=%d event=%d/%d type=%s room=%d hops=%d source=%s",
                 idx,
                 event_ordinal, event_total,
                 perception_event_name(ev->type),
                 location_room_id(&ev->sound_noise.location),
                 ev->sound_noise.room_hops,
                 source_ref);
            break;
        }
        case PERCEPT_EVENT_SOUND_DOOR:
        {
            char source_ref[128] = {0};
            debug_handle_ref_format(ev->sound_door.source_entity, source_ref, sizeof(source_ref));
            LOGC(LOGCAT(PERCEPTION_PROCESS), LOG_LVL_DEBUG,
                 "perception/process/events: listener=%d event=%d/%d type=%s connector=%d room=%d source=%s",
                 idx,
                 event_ordinal, event_total,
                 perception_event_name(ev->type),
                 ev->sound_door.connector_id,
                 location_room_id(&ev->sound_door.location),
                 source_ref);
            break;
        }
        case PERCEPT_EVENT_SIGHT_TARGET_SEEN: {
            char subject_ref[128] = {0};
            debug_handle_ref_format(ev->sight_seen.subject, subject_ref, sizeof(subject_ref));
            LOGC(LOGCAT(PERCEPTION_PROCESS), LOG_LVL_DEBUG,
                 "perception/process/events: listener=%d event=%d/%d type=%s subject=%s room=%d pos=(%.0f,%.0f)",
                 idx,
                 event_ordinal, event_total,
                 perception_event_name(ev->type),
                 subject_ref,
                 location_room_id(&ev->sight_seen.location),
                 ev->sight_seen.location.x,
                 ev->sight_seen.location.y);
            break;
        }
        case PERCEPT_EVENT_SIGHT_TARGET_LOST: {
            char subject_ref[128] = {0};
            debug_handle_ref_format(ev->sight_lost.subject, subject_ref, sizeof(subject_ref));
            LOGC(LOGCAT(PERCEPTION_PROCESS), LOG_LVL_DEBUG,
                 "perception/process/events: listener=%d event=%d/%d type=%s subject=%s room=%d pos=(%.0f,%.0f)",
                 idx,
                 event_ordinal, event_total,
                 perception_event_name(ev->type),
                 subject_ref,
                 location_room_id(&ev->sight_lost.last_location),
                 ev->sight_lost.last_location.x,
                 ev->sight_lost.last_location.y);
            break;
        }
        case PERCEPT_EVENT_ALLY_REPORT: {
            char reporter_ref[128] = {0};
            char subject_ref[128] = {0};
            debug_handle_ref_format(ev->ally_report.reporter, reporter_ref, sizeof(reporter_ref));
            debug_handle_ref_format(ev->ally_report.subject, subject_ref, sizeof(subject_ref));
            LOGC(LOGCAT(PERCEPTION_PROCESS), LOG_LVL_DEBUG,
                 "perception/process/events: listener=%d event=%d/%d type=%s reporter=%s subject=%s room=%d pos=(%.0f,%.0f)",
                 idx,
                 event_ordinal, event_total,
                 perception_event_name(ev->type),
                 reporter_ref,
                 subject_ref,
                 location_room_id(&ev->ally_report.location),
                 ev->ally_report.location.x,
                 ev->ally_report.location.y);
            break;
        }
        case PERCEPT_EVENT_NONE:
        default:
            break;
    }
}

static void perception_log_inbox_events(int idx, const char* listener_ref)
{
    if (!listener_ref) return;
    cmp_perception_inbox_t* inbox = &cmp_perception_inbox[idx];
    if (inbox->count == 0) return;
    if (perception_process_events_log_get_mask() == 0u) return;

    bool header_logged = false;
    for (int n = 0; n < inbox->count; ++n) {
        const int at = (int)((inbox->head + (uint16_t)n) % PERCEPTION_INBOX_CAP);
        const perception_event_t* ev = &inbox->events[at];
        if (!perception_process_events_log_enabled_for_type(ev->type)) continue;

        if (!header_logged) {
            LOGC(LOGCAT(PERCEPTION_PROCESS), LOG_LVL_DEBUG,
                 "perception/process/events: listener=%s inbox_count=%u",
                 listener_ref,
                 (unsigned)inbox->count);
            header_logged = true;
        }
        perception_log_event_detail(idx, n + 1, inbox->count, ev);
    }
}

static bool ai_facts_equal_for_log(const cmp_ai_facts_t* a, const cmp_ai_facts_t* b)
{
    if (!a || !b) return false;

    return a->sight.visible_now == b->sight.visible_now
        && location_point_equals(&a->sight.visible_target_loc, &b->sight.visible_target_loc)
        && a->sight.has_last_seen == b->sight.has_last_seen
        && location_point_equals(&a->sight.last_seen_loc, &b->sight.last_seen_loc)
        && a->hearing.heard_now == b->hearing.heard_now
        && location_point_equals(&a->hearing.heard_loc, &b->hearing.heard_loc)
        && a->hearing.has_last_heard == b->hearing.has_last_heard
        && location_point_equals(&a->hearing.last_heard_loc, &b->hearing.last_heard_loc)
        && a->report.reported_now == b->report.reported_now
        && location_point_equals(&a->report.report_loc, &b->report.report_loc)
        && a->report.has_last_report == b->report.has_last_report
        && location_point_equals(&a->report.last_report_loc, &b->report.last_report_loc);
}

static void perception_log_facts_diff(const char* listener_ref,
                                      const cmp_ai_facts_t* before,
                                      const cmp_ai_facts_t* after)
{
    if (!listener_ref || !before || !after) return;
    if (ai_facts_equal_for_log(before, after)) return;

    const bool sight_changed =
        before->sight.visible_now != after->sight.visible_now
        || !location_point_equals(&before->sight.visible_target_loc, &after->sight.visible_target_loc)
        || before->sight.has_last_seen != after->sight.has_last_seen
        || !location_point_equals(&before->sight.last_seen_loc, &after->sight.last_seen_loc);
    const bool hearing_changed =
        before->hearing.heard_now != after->hearing.heard_now
        || !location_point_equals(&before->hearing.heard_loc, &after->hearing.heard_loc)
        || before->hearing.has_last_heard != after->hearing.has_last_heard
        || !location_point_equals(&before->hearing.last_heard_loc, &after->hearing.last_heard_loc);
    const bool report_changed =
        before->report.reported_now != after->report.reported_now
        || !location_point_equals(&before->report.report_loc, &after->report.report_loc)
        || before->report.has_last_report != after->report.has_last_report
        || !location_point_equals(&before->report.last_report_loc, &after->report.last_report_loc);

    LOGC(LOGCAT(PERCEPTION_PROCESS), LOG_LVL_DEBUG,
         "perception/process/facts: listener=%s changed sight=%d hearing=%d report=%d",
         listener_ref,
         sight_changed ? 1 : 0,
         hearing_changed ? 1 : 0,
         report_changed ? 1 : 0);

    if (sight_changed) {
        LOGC(LOGCAT(PERCEPTION_PROCESS), LOG_LVL_DEBUG,
             "perception/process/facts: listener=%s sight visible %d->%d target_room %d->%d last_seen_room %d->%d",
             listener_ref,
             before->sight.visible_now ? 1 : 0,
             after->sight.visible_now ? 1 : 0,
             location_room_id(&before->sight.visible_target_loc),
             location_room_id(&after->sight.visible_target_loc),
             location_room_id(&before->sight.last_seen_loc),
             location_room_id(&after->sight.last_seen_loc));
    }
    if (hearing_changed) {
        LOGC(LOGCAT(PERCEPTION_PROCESS), LOG_LVL_DEBUG,
             "perception/process/facts: listener=%s hearing heard_now %d->%d heard_room %d->%d",
             listener_ref,
             before->hearing.heard_now ? 1 : 0,
             after->hearing.heard_now ? 1 : 0,
             location_room_id(&before->hearing.heard_loc),
             location_room_id(&after->hearing.heard_loc));
    }
    if (report_changed) {
        LOGC(LOGCAT(PERCEPTION_PROCESS), LOG_LVL_DEBUG,
             "perception/process/facts: listener=%s report reported_now %d->%d report_room %d->%d",
             listener_ref,
             before->report.reported_now ? 1 : 0,
             after->report.reported_now ? 1 : 0,
             location_room_id(&before->report.report_loc),
             location_room_id(&after->report.report_loc));
    }
}
#endif

/* ── Door traversal inference ─────────────────────────────────────────── */

static void infer_door_traversal(int idx, cmp_ai_facts_t* facts,
                                 float ai_x, float ai_y,
                                 float last_seen_x, float last_seen_y)
{
    (void)idx;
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

    if (best_idx < 0) return;

    const area_door_t* door = &areas->doors[best_idx];
    int far_room = (door->room_a == ai_room) ? (int)door->room_b : (int)door->room_a;
    if (far_room < 0) return;

    float tx, ty;
    if (!door_registry_connector_room_point(best_idx, far_room, &tx, &ty)) {
        tx = door->rect_x + door->rect_w * 0.5f;
        ty = door->rect_y + door->rect_h * 0.5f;
    }

    facts->sight.has_last_seen = true;
    facts->sight.last_seen_loc = location_point_room(far_room, tx, ty);
    facts->sight.time_since_last_seen_sec = 0.0f;

}

/* ── Process a single perception event for an entity ─────────────────── */

static void apply_sight_seen(int idx, cmp_ai_facts_t* facts,
                             const perception_sight_seen_event_t* ev)
{
    (void)idx;
    facts->sight.visible_now = true;
    facts->sight.visible_target = ev->subject;
    facts->sight.visible_target_loc = ev->location;
    facts->sight.has_last_seen = true;
    facts->sight.last_seen_loc = ev->location;
    facts->sight.time_since_last_seen_sec = 0.0f;
}

static void apply_sight_lost(int idx, cmp_ai_facts_t* facts,
                             const perception_sight_lost_event_t* ev)
{
    facts->sight.visible_now = false;
    facts->sight.visible_target = ecs_null();

    float last_x = ev->last_location.has_position
        ? ev->last_location.x
        : facts->sight.last_seen_loc.x;
    float last_y = ev->last_location.has_position
        ? ev->last_location.y
        : facts->sight.last_seen_loc.y;

    if (location_point_strategic_valid(&ev->last_location)) {
        facts->sight.has_last_seen = true;
        facts->sight.last_seen_loc = ev->last_location;
    }

    infer_door_traversal(idx, facts,
                         cmp_pos[idx].x, cmp_pos[idx].y,
                         last_x, last_y);
}

/* Sound and ally report: write a signal for the arbitrator; do NOT write ai->state. */
static bool apply_sound(int idx, cmp_ai_facts_t* facts,
                        const location_point_t* location)
{
    (void)idx;
    if (!location_point_strategic_valid(location)) return false;

    facts->hearing.heard_now = true;
    facts->hearing.heard_loc = *location;
    facts->hearing.has_last_heard = true;
    facts->hearing.last_heard_loc = *location;
    facts->hearing.time_since_last_heard_sec = 0.0f;
    return true;
}

static bool sound_source_is_listener(int idx, ecs_entity_t source_entity)
{
    int source_idx = ent_index_checked(source_entity);
    return source_idx >= 0 && source_idx == idx;
}

static bool apply_ally_report(int idx, cmp_ai_facts_t* facts,
                              const perception_ally_report_event_t* ev)
{
    (void)idx;
    if (!location_point_strategic_valid(&ev->location)) return false;

    facts->report.reported_now = true;
    facts->report.report_loc = ev->location;
    facts->report.has_last_report = true;
    facts->report.last_report_loc = ev->location;
    facts->report.time_since_last_report_sec = 0.0f;
    return true;
}

/* ── System main loop ─────────────────────────────────────────────────── */

static void sys_perception_process_impl(float dt)
{
    (void)dt;

    for (int idx = 0; idx < ECS_MAX_ENTITIES; ++idx) {
        if (!ecs_alive_idx(idx)) continue;
        const ComponentMask req = CMP_MASK(CMP_PERCEPTION_INBOX) | CMP_MASK(CMP_AI_FACTS);
        if ((ecs_mask[idx] & req) != req) continue;

        cmp_ai_facts_t* facts = &cmp_ai_facts[idx];
        char listener_ref[128] = {0};
        debug_handle_ref_format(handle_from_index(idx), listener_ref, sizeof(listener_ref));
#if DEBUG_BUILD
        cmp_ai_facts_t facts_before = *facts;
#endif
        perception_event_t ev;

        if (facts->sight.visible_now) {
            facts->sight.time_since_last_seen_sec = 0.0f;
        } else {
            facts->sight.time_since_last_seen_sec += dt;
        }
        if (facts->hearing.has_last_heard) {
            facts->hearing.time_since_last_heard_sec += dt;
        }
        if (facts->report.has_last_report) {
            facts->report.time_since_last_report_sec += dt;
        }

        /* Frame edge signals are recomputed from events consumed this tick. */
        facts->hearing.heard_now = false;
        facts->hearing.heard_loc = location_point_invalid();
        facts->report.reported_now = false;
        facts->report.report_loc = location_point_invalid();

#if DEBUG_BUILD
        perception_log_inbox_events(idx, listener_ref);
#endif
        while (cmp_perception_inbox_pop(idx, &ev)) {
            switch (ev.type) {
                case PERCEPT_EVENT_SIGHT_TARGET_SEEN:
                    apply_sight_seen(idx, facts, &ev.sight_seen);
                    break;

                case PERCEPT_EVENT_SIGHT_TARGET_LOST:
                    apply_sight_lost(idx, facts, &ev.sight_lost);
                    break;

                case PERCEPT_EVENT_SOUND_NOISE:
                    if (sound_source_is_listener(idx, ev.sound_noise.source_entity)) {
#if DEBUG_BUILD
                        if (perception_process_events_log_enabled_for_type(ev.type)) {
                            char source_ref[128] = {0};
                            debug_handle_ref_format(ev.sound_noise.source_entity, source_ref, sizeof(source_ref));
                            LOGC(LOGCAT(PERCEPTION_PROCESS), LOG_LVL_DEBUG,
                                 "perception/process/events: listener=%d type=%s ignored_self_source=%s",
                                 idx, perception_event_name(ev.type), source_ref);
                        }
#endif
                        break;
                    }
                    if (apply_sound(idx, facts, &ev.sound_noise.location)) {
                        awareness_indicator_push_sound_heard(handle_from_index(idx));
                    }
                    break;

                case PERCEPT_EVENT_SOUND_DOOR:
                    if (sound_source_is_listener(idx, ev.sound_door.source_entity)) {
#if DEBUG_BUILD
                        if (perception_process_events_log_enabled_for_type(ev.type)) {
                            char source_ref[128] = {0};
                            debug_handle_ref_format(ev.sound_door.source_entity, source_ref, sizeof(source_ref));
                            LOGC(LOGCAT(PERCEPTION_PROCESS), LOG_LVL_DEBUG,
                                 "perception/process/events: listener=%d type=%s ignored_self_source=%s",
                                 idx, perception_event_name(ev.type), source_ref);
                        }
#endif
                        break;
                    }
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
        }
#if DEBUG_BUILD
        if (perception_process_facts_log_get_enabled()) {
            perception_log_facts_diff(listener_ref, &facts_before, facts);
        }
#endif
    }
}

void sys_perception_process(float dt)
{
    sys_perception_process_impl(dt);
}

SYSTEMS_ADAPT_DT(sys_perception_process_adapt, sys_perception_process)
