#include "game/ecs/ecs_game.h"

#include "engine/app/engine_scheduler/engine_scheduler.h"
#include "engine/ecs/ecs_proximity.h"
#include "engine/services/effects/fx_anim_library.h"
#include "game/game_fx_ids.h"
#include "game/services/navigation/location_point.h"

static bool movement_alarm_player_in_trigger(int alarm_idx, ecs_entity_t* out_player)
{
    ecs_entity_t owner = handle_from_index(alarm_idx);
    ecs_prox_iter_t it;
    ecs_prox_view_t v;

    it = ecs_prox_enter_begin();
    while (ecs_prox_enter_next(&it, &v)) {
        if (v.trigger_owner.idx != owner.idx || v.trigger_owner.gen != owner.gen) continue;
        int mi = ent_index_checked(v.matched_entity);
        if (mi >= 0 && (ecs_mask[mi] & CMP_MASK(CMP_PLAYER))) {
            if (out_player) *out_player = v.matched_entity;
            return true;
        }
    }

    it = ecs_prox_stay_begin();
    while (ecs_prox_stay_next(&it, &v)) {
        if (v.trigger_owner.idx != owner.idx || v.trigger_owner.gen != owner.gen) continue;
        int mi = ent_index_checked(v.matched_entity);
        if (mi >= 0 && (ecs_mask[mi] & CMP_MASK(CMP_PLAYER))) {
            if (out_player) *out_player = v.matched_entity;
            return true;
        }
    }

    return false;
}

static bool movement_alarm_player_moving(ecs_entity_t player, float velocity_threshold,
                                         location_point_t* out_loc)
{
    int idx = ent_index_checked(player);
    if (idx < 0 || !ecs_alive_idx(idx)) return false;
    if ((ecs_mask[idx] & (CMP_MASK(CMP_PLAYER) | CMP_MASK(CMP_VEL) | CMP_MASK(CMP_POS)))
        != (CMP_MASK(CMP_PLAYER) | CMP_MASK(CMP_VEL) | CMP_MASK(CMP_POS))) {
        return false;
    }

    float speed2 = cmp_vel[idx].x * cmp_vel[idx].x + cmp_vel[idx].y * cmp_vel[idx].y;
    if (speed2 < velocity_threshold * velocity_threshold) return false;

    if (out_loc) {
        *out_loc = location_point_from_world(cmp_pos[idx].x, cmp_pos[idx].y);
    }
    return true;
}

static void movement_alarm_report_player(int alarm_idx, ecs_entity_t player, location_point_t loc)
{
    cmp_movement_alarm_t* alarm = &cmp_movement_alarm[alarm_idx];
    int base_idx = ent_index_checked(alarm->base);
    if (base_idx < 0 || !ecs_alive_idx(base_idx)) return;
    if ((ecs_mask[base_idx] & CMP_MASK(CMP_PERCEPTION_INBOX)) == 0) return;

    perception_event_t ev = {0};
    ev.ally_report.type = PERCEPT_EVENT_ALLY_REPORT;
    ev.ally_report.reporter = handle_from_index(alarm_idx);
    ev.ally_report.subject = player;
    ev.ally_report.location = loc;
    if (cmp_perception_inbox_push(base_idx, &ev)) {
        alarm->reported_this_activation = true;
    }
}

static void movement_alarm_spawn_alert_fx(int alarm_idx)
{
    if (alarm_idx < 0 || alarm_idx >= ECS_MAX_ENTITIES) return;
    if (!ecs_alive_idx(alarm_idx)) return;
    if ((ecs_mask[alarm_idx] & CMP_MASK(CMP_POS)) == 0) return;

    (void)fx_anim_library_spawn(GAME_FX_ALERT, (gfx_vec2){ cmp_pos[alarm_idx].x, cmp_pos[alarm_idx].y });
}

static void movement_alarm_enter_passive(cmp_movement_alarm_t* alarm)
{
    alarm->state = ALARM_STATE_PASSIVE;
    alarm->state_timer_sec = 0.0f;
    alarm->reported_this_activation = false;
    alarm->cooldown_from_alert = false;
}

static void movement_alarm_enter_warmup(cmp_movement_alarm_t* alarm)
{
    alarm->state = ALARM_STATE_WARMUP;
    alarm->state_timer_sec = alarm->warmup_sec;
    alarm->reported_this_activation = false;
    alarm->cooldown_from_alert = false;
}

static void movement_alarm_enter_active(cmp_movement_alarm_t* alarm)
{
    alarm->state = ALARM_STATE_ACTIVE;
    alarm->state_timer_sec = alarm->active_sec;
    alarm->reported_this_activation = false;
    alarm->cooldown_from_alert = false;
}

static void movement_alarm_enter_alerted(cmp_movement_alarm_t* alarm)
{
    alarm->state = ALARM_STATE_ALERTED;
    alarm->state_timer_sec = 0.0f;
}

static void movement_alarm_enter_cooldown(cmp_movement_alarm_t* alarm, bool from_alert)
{
    alarm->state = ALARM_STATE_COOLDOWN;
    alarm->state_timer_sec = alarm->cooldown_sec;
    alarm->reported_this_activation = false;
    alarm->cooldown_from_alert = from_alert;
}

static void sys_movement_alarm_tick(float dt)
{
    if (dt < 0.0f) dt = 0.0f;

    for (int i = 0; i < ECS_MAX_ENTITIES; ++i) {
        if (!ecs_alive_idx(i)) continue;
        if ((ecs_mask[i] & CMP_MASK(CMP_MOVEMENT_ALARM)) == 0) continue;

        cmp_movement_alarm_t* alarm = &cmp_movement_alarm[i];
        ecs_entity_t player = ecs_null();

        switch (alarm->state) {
            case ALARM_STATE_PASSIVE:
                if (movement_alarm_player_in_trigger(i, &player)) {
                    movement_alarm_enter_warmup(alarm);
                }
                break;

            case ALARM_STATE_WARMUP:
                alarm->state_timer_sec -= dt;
                if (alarm->state_timer_sec <= 0.0f) {
                    movement_alarm_enter_active(alarm);
                }
                break;

            case ALARM_STATE_ACTIVE:
                if (movement_alarm_player_in_trigger(i, &player)) {
                    location_point_t loc = location_point_invalid();
                    if (movement_alarm_player_moving(player, alarm->velocity_threshold, &loc)) {
                        if (!alarm->reported_this_activation) {
                            movement_alarm_report_player(i, player, loc);
                        }
                        movement_alarm_spawn_alert_fx(i);
                        movement_alarm_enter_alerted(alarm);
                        break;
                    }
                }

                alarm->state_timer_sec -= dt;
                if (alarm->state_timer_sec <= 0.0f) {
                    movement_alarm_enter_cooldown(alarm, false);
                }
                break;

            case ALARM_STATE_ALERTED:
                if (movement_alarm_player_in_trigger(i, &player)) {
                    location_point_t loc = location_point_invalid();
                    if (movement_alarm_player_moving(player, alarm->velocity_threshold, &loc)) {
                        if (!alarm->reported_this_activation) {
                            movement_alarm_report_player(i, player, loc);
                        }
                        break;
                    }
                }
                movement_alarm_enter_cooldown(alarm, true);
                break;

            case ALARM_STATE_COOLDOWN:
                alarm->state_timer_sec -= dt;
                if (alarm->state_timer_sec <= 0.0f) {
                    movement_alarm_enter_passive(alarm);
                }
                break;
        }
    }
}

SYSTEMS_ADAPT_DT(sys_movement_alarm_tick_adapt, sys_movement_alarm_tick)
