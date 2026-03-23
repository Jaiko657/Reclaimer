#include "game/ecs/ecs_game.h"

ecs_component_t CMP_MOVEMENT_ALARM;
cmp_movement_alarm_t cmp_movement_alarm[ECS_MAX_ENTITIES];

static void ecs_movement_alarm_on_destroy(int idx)
{
    if (idx < 0 || idx >= ECS_MAX_ENTITIES) return;
    cmp_movement_alarm[idx] = (cmp_movement_alarm_t){0};
}

void ecs_component_movement_alarm_register(void)
{
    CMP_MOVEMENT_ALARM = ecs_component_register("MOVEMENT_ALARM");
    ecs_register_component_destroy_hook(CMP_MOVEMENT_ALARM, ecs_movement_alarm_on_destroy);
}

void cmp_add_movement_alarm(ecs_entity_t e, float warmup_sec, float active_sec,
                            float cooldown_sec, float velocity_threshold)
{
    int idx = ent_index_checked(e);
    if (idx < 0) return;

    if (warmup_sec < 0.0f) warmup_sec = 0.0f;
    if (active_sec <= 0.0f) active_sec = 0.25f;
    if (cooldown_sec < 0.0f) cooldown_sec = 0.0f;
    if (velocity_threshold < 0.0f) velocity_threshold = 0.0f;

    cmp_movement_alarm[idx] = (cmp_movement_alarm_t){
        .state = ALARM_STATE_PASSIVE,
        .state_timer_sec = 0.0f,
        .warmup_sec = warmup_sec,
        .active_sec = active_sec,
        .cooldown_sec = cooldown_sec,
        .velocity_threshold = velocity_threshold,
        .base = ecs_null(),
        .reported_this_activation = false,
        .cooldown_from_alert = false,
    };
    ecs_mask[idx] |= CMP_MASK(CMP_MOVEMENT_ALARM);
}
