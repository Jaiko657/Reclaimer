#include "game/ecs/ecs_game.h"
#include "game/perception/perception_debug.h"

#if DEBUG_BUILD
static const char* perception_event_name(perception_event_type_t type)
{
    switch (type) {
        case PERCEPT_EVENT_SOUND_NOISE:      return "sound_noise";
        case PERCEPT_EVENT_SOUND_DOOR:       return "sound_door";
        case PERCEPT_EVENT_SIGHT_TARGET_SEEN:return "sight_seen";
        case PERCEPT_EVENT_SIGHT_TARGET_LOST:return "sight_lost";
        default:                             return "none";
    }
}
#endif

ecs_component_t CMP_PERCEPTION_INBOX;
cmp_perception_inbox_t cmp_perception_inbox[ECS_MAX_ENTITIES];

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

    if (inbox->count >= PERCEPTION_INBOX_CAP) {
        /* Drop oldest to make room */
        inbox->head = (inbox->head + 1) % PERCEPTION_INBOX_CAP;
        inbox->count--;
        inbox->dropped++;
        PERCEPTION_LOG(PERCEPTION_LOG_INBOX,
                       "perception/entity_inbox: overflow listener=%d dropped_total=%u\n",
                       idx, (unsigned)inbox->dropped);
    }

    inbox->events[inbox->tail] = *ev;
    inbox->tail = (inbox->tail + 1) % PERCEPTION_INBOX_CAP;
    inbox->count++;
    PERCEPTION_LOG(PERCEPTION_LOG_INBOX,
                   "perception/entity_inbox: push listener=%d type=%s size=%u\n",
                   idx, perception_event_name(ev->type), (unsigned)inbox->count);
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
    if (out_ev) {
        PERCEPTION_LOG(PERCEPTION_LOG_INBOX,
                       "perception/entity_inbox: pop listener=%d type=%s size=%u\n",
                       idx, perception_event_name(out_ev->type), (unsigned)inbox->count);
    }
    return true;
}
