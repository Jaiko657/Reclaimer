#include "game/ecs/ecs_game.h"

ecs_component_t CMP_PERCEPTION_INBOX;
cmp_perception_inbox_t cmp_perception_inbox[ECS_MAX_ENTITIES];

static bool perception_events_identical(const perception_event_t* a, const perception_event_t* b)
{
    if (!a || !b) return false;
    if (a->type != b->type) return false;

    switch (a->type) {
        case PERCEPT_EVENT_SOUND_NOISE:
            return a->sound_noise.room_hops == b->sound_noise.room_hops
                && a->sound_noise.source_entity.idx == b->sound_noise.source_entity.idx
                && a->sound_noise.source_entity.gen == b->sound_noise.source_entity.gen
                && location_point_equals(&a->sound_noise.location, &b->sound_noise.location);
        case PERCEPT_EVENT_SOUND_DOOR:
            return a->sound_door.connector_id == b->sound_door.connector_id
                && a->sound_door.source_entity.idx == b->sound_door.source_entity.idx
                && a->sound_door.source_entity.gen == b->sound_door.source_entity.gen
                && location_point_equals(&a->sound_door.location, &b->sound_door.location);
        case PERCEPT_EVENT_SIGHT_TARGET_SEEN:
            return a->sight_seen.subject.idx == b->sight_seen.subject.idx
                && a->sight_seen.subject.gen == b->sight_seen.subject.gen
                && location_point_equals(&a->sight_seen.location, &b->sight_seen.location);
        case PERCEPT_EVENT_SIGHT_TARGET_LOST:
            return a->sight_lost.subject.idx == b->sight_lost.subject.idx
                && a->sight_lost.subject.gen == b->sight_lost.subject.gen
                && location_point_equals(&a->sight_lost.last_location, &b->sight_lost.last_location);
        case PERCEPT_EVENT_ALLY_REPORT:
            return a->ally_report.reporter.idx == b->ally_report.reporter.idx
                && a->ally_report.reporter.gen == b->ally_report.reporter.gen
                && a->ally_report.subject.idx == b->ally_report.subject.idx
                && a->ally_report.subject.gen == b->ally_report.subject.gen
                && location_point_equals(&a->ally_report.location, &b->ally_report.location);
        case PERCEPT_EVENT_NONE:
        default:
            return false;
    }
}

static void ecs_perception_inbox_on_destroy(int idx)
{
    if (idx < 0 || idx >= ECS_MAX_ENTITIES) return;
    cmp_perception_inbox[idx] = (cmp_perception_inbox_t){0};
}

void ecs_component_perception_inbox_register(void)
{
    CMP_PERCEPTION_INBOX = ecs_component_register("PERCEPTION_INBOX");
    ecs_register_component_destroy_hook(CMP_PERCEPTION_INBOX, ecs_perception_inbox_on_destroy);
}

void cmp_add_perception_inbox(ecs_entity_t e)
{
    int idx = ent_index_checked(e);
    if (idx < 0) return;

    cmp_perception_inbox[idx] = (cmp_perception_inbox_t){0};
    ecs_mask[idx] |= CMP_MASK(CMP_PERCEPTION_INBOX);
}

bool cmp_perception_inbox_push(int idx, const perception_event_t* ev)
{
    if (idx < 0 || idx >= ECS_MAX_ENTITIES) return false;
    if ((ecs_mask[idx] & CMP_MASK(CMP_PERCEPTION_INBOX)) == 0) return false;
    if (!ev || ev->type == PERCEPT_EVENT_NONE) return false;

    cmp_perception_inbox_t* inbox = &cmp_perception_inbox[idx];
    if (inbox->has_last_pushed_event &&
        perception_events_identical(&inbox->last_pushed_event, ev)) {
        return false;
    }

    if (inbox->count >= PERCEPTION_INBOX_CAP) {
        /* Drop oldest to make room */
        inbox->head = (inbox->head + 1) % PERCEPTION_INBOX_CAP;
        inbox->count--;
        inbox->dropped++;
    }

    inbox->events[inbox->tail] = *ev;
    inbox->tail = (inbox->tail + 1) % PERCEPTION_INBOX_CAP;
    inbox->count++;
    inbox->last_pushed_event = *ev;
    inbox->has_last_pushed_event = true;
    return true;
}

bool cmp_perception_inbox_pop(int idx, perception_event_t* out_ev)
{
    if (idx < 0 || idx >= ECS_MAX_ENTITIES) return false;
    if ((ecs_mask[idx] & CMP_MASK(CMP_PERCEPTION_INBOX)) == 0) return false;

    cmp_perception_inbox_t* inbox = &cmp_perception_inbox[idx];
    if (inbox->count == 0) return false;

    if (out_ev) *out_ev = inbox->events[inbox->head];
    inbox->head = (inbox->head + 1) % PERCEPTION_INBOX_CAP;
    inbox->count--;
    return true;
}
