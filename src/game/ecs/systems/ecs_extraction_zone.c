#include "game/ecs/ecs_game.h"

#include "engine/app/engine_scheduler/engine_scheduler.h"
#include "engine/ecs/ecs_proximity.h"
#include "engine/services/name_entity_map/name_entity_map.h"
#include "game/services/level/game_level_manager.h"
#include "game/services/extraction/game_extraction_status.h"
#include "game/services/doors/door_registry.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#define EXTRACTION_COUNTDOWN_SEC 5.0f

static void unlock_extraction_door(void)
{
    ecs_entity_t door_e;
    if (!name_entity_map_get("extraction_door", &door_e)) return;
    int idx = ent_index_checked(door_e);
    if (idx < 0 || !(ecs_mask[idx] & CMP_MASK(CMP_DOOR))) return;
    if (!cmp_door[idx].locked) return;
    cmp_door[idx].locked = false;
    door_registry_update_entity(door_e);
}

static void set_entity_green_pulse(ecs_entity_t e, float thickness)
{
    int idx = ent_index_checked(e);
    if (idx < 0 || !(ecs_mask[idx] & CMP_MASK(CMP_SPR))) return;
    cmp_spr[idx].fx.highlighted     = true;
    cmp_spr[idx].fx.highlight_color = (gfx_color){ 50, 255, 80, 255 };
    cmp_spr[idx].fx.highlight_thickness = (int)thickness;
}

static void clear_entity_highlight(ecs_entity_t e)
{
    int idx = ent_index_checked(e);
    if (idx < 0 || !(ecs_mask[idx] & CMP_MASK(CMP_SPR))) return;
    cmp_spr[idx].fx.highlighted = false;
}

static void sys_extraction_zone_tick(float dt)
{
    for (int zone_idx = 0; zone_idx < ECS_MAX_ENTITIES; zone_idx++) {
        if (!(ecs_mask[zone_idx] & CMP_MASK(CMP_EXTRACTION_ZONE))) continue;
        if (!(ecs_mask[zone_idx] & CMP_MASK(CMP_TRIGGER)))         continue;

        cmp_extraction_zone_t* zone = &cmp_extraction_zone[zone_idx];
        ecs_entity_t zone_entity = handle_from_index(zone_idx);

        if (game_extraction_status_get() == EXTRACTION_READY && !zone->door_unlocked_notified) {
            unlock_extraction_door();
            zone->door_unlocked_notified = true;
        }

        bool player_present = false;
        bool tardas_present = false;
        ecs_entity_t player_entity = ecs_null();
        ecs_entity_t tardas_entity = ecs_null();

        ecs_prox_iter_t it = ecs_prox_stay_begin();
        ecs_prox_view_t v;
        while (ecs_prox_stay_next(&it, &v)) {
            if (v.trigger_owner.idx != zone_entity.idx || v.trigger_owner.gen != zone_entity.gen) continue;
            int matched_idx = ent_index_checked(v.matched_entity);
            if (matched_idx < 0) continue;
            if (ecs_role_is_player_idx(matched_idx)) {
                player_present = true;
                player_entity  = v.matched_entity;
            } else if (ecs_mask[matched_idx] & CMP_MASK(CMP_TARDAS)) {
                tardas_present = true;
                tardas_entity  = v.matched_entity;
            }
        }

        if (!(ecs_mask[zone_idx] & CMP_MASK(CMP_BILLBOARD))) continue;
        cmp_billboard_t* bb = &cmp_billboard[zone_idx];

        switch (zone->state) {
            case EXTRACTION_ZONE_IDLE:
                bb->state = BILLBOARD_INACTIVE;
                if (player_present && tardas_present) {
                    zone->state        = EXTRACTION_ZONE_COUNTDOWN;
                    zone->countdown_sec = EXTRACTION_COUNTDOWN_SEC;
                    zone->pulse_phase   = 0.0f;
                } else if (player_present) {
                    zone->state = EXTRACTION_ZONE_AWAITING_TARDAS;
                    strncpy(bb->text, "Bring tardas to extraction zone", sizeof(bb->text) - 1);
                    bb->state = BILLBOARD_ACTIVE;
                }
                break;

            case EXTRACTION_ZONE_AWAITING_TARDAS:
                if (!player_present) {
                    zone->state = EXTRACTION_ZONE_IDLE;
                    bb->state   = BILLBOARD_INACTIVE;
                } else if (tardas_present) {
                    zone->state        = EXTRACTION_ZONE_COUNTDOWN;
                    zone->countdown_sec = EXTRACTION_COUNTDOWN_SEC;
                    zone->pulse_phase   = 0.0f;
                    bb->state = BILLBOARD_INACTIVE;
                }
                break;

            case EXTRACTION_ZONE_COUNTDOWN:
                if (!player_present || !tardas_present) {
                    zone->state = EXTRACTION_ZONE_IDLE;
                    bb->state   = BILLBOARD_INACTIVE;
                    clear_entity_highlight(player_entity);
                    clear_entity_highlight(tardas_entity);
                    break;
                }

                zone->countdown_sec -= dt;
                zone->pulse_phase   += dt * 2.0f;

                {
                    float pulse     = 0.5f + 0.5f * sinf(zone->pulse_phase * 6.2832f);
                    float thickness = 1.0f + pulse * 3.0f;
                    set_entity_green_pulse(player_entity, thickness);
                    set_entity_green_pulse(tardas_entity, thickness);

                    int secs_left = (int)ceilf(zone->countdown_sec);
                    if (secs_left < 1) secs_left = 1;
                    snprintf(bb->text, sizeof(bb->text), "Extracting in %d...", secs_left);
                    bb->state = BILLBOARD_ACTIVE;
                }

                if (zone->countdown_sec <= 0.0f) {
                    ecs_mask[zone_idx] &= ~CMP_MASK(CMP_TRIGGER); // stop billboard system re-activating
                    bb->state = BILLBOARD_INACTIVE;
                    clear_entity_highlight(player_entity);
                    clear_entity_highlight(tardas_entity);
                    game_level_manager_request_return_to_hub();
                    zone->state = EXTRACTION_ZONE_TRIGGERED;
                }
                break;

            case EXTRACTION_ZONE_TRIGGERED:
                bb->state = BILLBOARD_INACTIVE;
                break;
        }
    }
}

SYSTEMS_ADAPT_DT(sys_extraction_zone_tick_adapt, sys_extraction_zone_tick)
