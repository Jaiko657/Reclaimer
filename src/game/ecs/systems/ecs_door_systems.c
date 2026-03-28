//==== FROM ecs_door_systems.c ====
#include "game/ecs/ecs_game.h"
#include "engine/ecs/ecs_proximity.h"
#include "engine/core/input/input.h"
#include "engine/core/logger/logger.h"
#include "engine/app/engine_scheduler/engine_scheduler.h"
#include "engine/services/effects/fx_anim_library.h"
#include "engine/world/world_map.h"
#include "game/game_fx_ids.h"
#include "game/services/doors/door_registry.h"

static void sys_doors_tick(float dt);
static bool s_lock_fx_known[ECS_MAX_ENTITIES];
static bool s_lock_fx_state[ECS_MAX_ENTITIES];

enum { DOOR_LOCKED_FRAME_INDEX = 4 };

#if DEBUG_BUILD
static const char* door_state_name(int s)
{
    switch (s) {
        case DOOR_CLOSED:  return "CLOSED";
        case DOOR_OPENING: return "OPENING";
        case DOOR_OPEN:    return "OPEN";
        case DOOR_CLOSING: return "CLOSING";
        default:           return "?";
    }
}

static const char* door_entity_label(int idx)
{
    if ((ecs_mask[idx] & CMP_MASK(CMP_NAME)) && cmp_name[idx].name[0])
        return cmp_name[idx].name;
    return "(door)";
}
#endif

static int door_frame_at(const tiled_tileset_t* ts, int base_tile, float t_ms, bool opening)
{
    if (!ts || base_tile < 0 || base_tile >= ts->tilecount) return base_tile;
    tiled_animation_t* anim = ts->anims ? &ts->anims[base_tile] : NULL;
    if (!anim || anim->frame_count == 0 || anim->total_duration_ms <= 0) return base_tile;

    int frame = base_tile;
    if (opening) {
        int acc = 0;
        for (size_t i = 0; i < anim->frame_count; ++i) {
            acc += anim->frames[i].duration_ms;
            if (t_ms < acc) { frame = anim->frames[i].tile_id; break; }
        }
        if (t_ms >= anim->total_duration_ms) frame = anim->frames[anim->frame_count - 1].tile_id;
    } else {
        int acc = 0;
        for (size_t i = anim->frame_count; i-- > 0; ) {
            acc += anim->frames[i].duration_ms;
            if (t_ms < acc) { frame = anim->frames[i].tile_id; break; }
        }
        if (t_ms >= anim->total_duration_ms) frame = anim->frames[0].tile_id;
    }
    return frame;
}

static int door_frame_at_index(const tiled_tileset_t* ts, int base_tile, int frame_index)
{
    if (!ts || base_tile < 0 || base_tile >= ts->tilecount) return base_tile;
    tiled_animation_t* anim = ts->anims ? &ts->anims[base_tile] : NULL;
    if (!anim || anim->frame_count == 0) return base_tile;

    size_t clamped = 0;
    if (frame_index > 0) {
        clamped = (size_t)frame_index;
        if (clamped >= anim->frame_count) clamped = anim->frame_count - 1u;
    }
    return anim->frames[clamped].tile_id;
}

static void door_apply_state(const cmp_door_t* d, float t_ms, bool play_forward)
{
    if (!d || !d->tiles || d->tile_count <= 0) return;
    const world_map_t* map = world_get_map();
    if (!map) return;

    for (int i = 0; i < d->tile_count; ++i) {
        const door_tile_info_t* t = &d->tiles[i];
        if (t->layer_idx < 0 || t->tileset_idx < 0 || t->base_tile_id < 0) continue;
        if ((size_t)t->layer_idx >= map->layer_count) continue;
        if ((size_t)t->tileset_idx >= map->tileset_count) continue;
        const tiled_tileset_t* ts = &map->tilesets[(size_t)t->tileset_idx];
        if (!ts) continue;
        int frame_tile = door_frame_at(ts, t->base_tile_id, t_ms, play_forward);
        uint32_t gid = (uint32_t)(ts->first_gid + frame_tile) | t->flip_flags;
        world_set_tile_gid(t->layer_idx, t->tx, t->ty, gid);
    }
}

static void door_apply_locked_frame(const cmp_door_t* d, int frame_index)
{
    if (!d || !d->tiles || d->tile_count <= 0) return;
    const world_map_t* map = world_get_map();
    if (!map) return;

    for (int i = 0; i < d->tile_count; ++i) {
        const door_tile_info_t* t = &d->tiles[i];
        if (t->layer_idx < 0 || t->tileset_idx < 0 || t->base_tile_id < 0) continue;
        if ((size_t)t->layer_idx >= map->layer_count) continue;
        if ((size_t)t->tileset_idx >= map->tileset_count) continue;
        const tiled_tileset_t* ts = &map->tilesets[(size_t)t->tileset_idx];
        if (!ts) continue;
        int frame_tile = door_frame_at_index(ts, t->base_tile_id, frame_index);
        uint32_t gid = (uint32_t)(ts->first_gid + frame_tile) | t->flip_flags;
        world_set_tile_gid(t->layer_idx, t->tx, t->ty, gid);
    }
}

static void door_emit_lock_toggle_fx(int door_idx)
{
    float x = 0.0f;
    float y = 0.0f;
    bool ok = false;

    int connector_id = door_registry_find_connector_for_entity(handle_from_index(door_idx));
    if (connector_id >= 0) {
        ok = door_registry_connector_center(connector_id, &x, &y);
    }
    if (!ok && (ecs_mask[door_idx] & CMP_MASK(CMP_POS))) {
        x = cmp_pos[door_idx].x;
        y = cmp_pos[door_idx].y;
        ok = true;
    }
    if (!ok) return;

    (void)fx_anim_library_spawn(GAME_FX_DOOR_LOCK_TOGGLE, (gfx_vec2){ .x = x, .y = y });
}

static void sys_doors_tick(float dt)
{
    if (!world_has_map()) return;
    for (int i = 0; i < ECS_MAX_ENTITIES; ++i) {
        if (!ecs_alive_idx(i) || (ecs_mask[i] & CMP_MASK(CMP_DOOR)) == 0) {
            s_lock_fx_known[i] = false;
        }
    }

    // Build intent from proximity stay/enter
    // (TRIGGER component filters for OPENS_DOOR, so we only get matching entities here)
    bool door_should_open[ECS_MAX_ENTITIES] = {0};
    ecs_entity_t door_open_source[ECS_MAX_ENTITIES] = {0};
    ecs_prox_iter_t stay_it = ecs_prox_stay_begin();
    ecs_prox_view_t v;
    while (ecs_prox_stay_next(&stay_it, &v)) {
        int a = ent_index_checked(v.trigger_owner);
        if (a >= 0 && (ecs_mask[a] & CMP_MASK(CMP_DOOR))) {
            door_should_open[a] = true;
            if (!ecs_alive_handle(door_open_source[a])) {
                door_open_source[a] = v.matched_entity;
            }
        }
    }
    ecs_prox_iter_t enter_it = ecs_prox_enter_begin();
    while (ecs_prox_enter_next(&enter_it, &v)) {
        int a = ent_index_checked(v.trigger_owner);
        if (a >= 0 && (ecs_mask[a] & CMP_MASK(CMP_DOOR))) {
            door_should_open[a] = true;
            door_open_source[a] = v.matched_entity;
        }
    }

    /* Nav-assisted door opening:
       if an OPENS_DOOR entity has reached a door-trigger segment and is waiting
       for the connector to open, treat that as open intent even if pure
       proximity didn't fire this tick (e.g., tiny collider at trigger point). */
    for (int i = 0; i < ECS_MAX_ENTITIES; ++i) {
        if (!ecs_alive_idx(i)) continue;
        const ComponentMask req = CMP_MASK(CMP_OPENS_DOOR)
                                | CMP_MASK(CMP_NAV_PLAN)
                                | CMP_MASK(CMP_NAV_INTENT);
        if ((ecs_mask[i] & req) != req) continue;

        const cmp_nav_plan_t* plan = &cmp_nav_plan[i];
        const cmp_nav_intent_t* nav = &cmp_nav_intent[i];
        if (!plan->route_valid || !plan->segment_goal_active) continue;
        if (nav->status != NAV_INTENT_REACHED) continue;

        int step = plan->strategic_step_index;
        int next_step = step + 1;
        if (next_step < 0 || next_step >= plan->strategic_route.count) continue;

        int connector_id = plan->strategic_route.steps[next_step].connector_id;
        if (connector_id < 0) continue;

        door_plan_record_t rec;
        if (!door_registry_get(connector_id, &rec)) continue;
        int door_idx = ent_index_checked(rec.door_entity);
        if (door_idx < 0 || !ecs_alive_idx(door_idx)) continue;
        if ((ecs_mask[door_idx] & CMP_MASK(CMP_DOOR)) == 0) continue;

        door_should_open[door_idx] = true;
        if (!ecs_alive_handle(door_open_source[door_idx])) {
            door_open_source[door_idx] = handle_from_index(i);
        }
    }

    for (int i = 0; i < ECS_MAX_ENTITIES; ++i) {
        if (!ecs_alive_idx(i)) continue;
        if ((ecs_mask[i] & CMP_MASK(CMP_DOOR)) != CMP_MASK(CMP_DOOR)) continue;
        cmp_door_t *d = &cmp_door[i];
        if (!s_lock_fx_known[i]) {
            s_lock_fx_known[i] = true;
            s_lock_fx_state[i] = d->locked;
        } else if (s_lock_fx_state[i] != d->locked) {
            s_lock_fx_state[i] = d->locked;
            door_emit_lock_toggle_fx(i);
        }
#if DEBUG_BUILD
        bool prev_intent = d->intent_open;
#endif
        d->intent_open = d->locked ? false : door_should_open[i];
#if DEBUG_BUILD
        if (door_registry_debug_get_logging() && prev_intent != d->intent_open) {
            LOGC(LOGCAT_DOOR, LOG_LVL_DEBUG,
                 "%s intent=%d prox=%d locked=%d state=%s",
                 door_entity_label(i),
                 d->intent_open ? 1 : 0,
                 door_should_open[i] ? 1 : 0,
                 d->locked ? 1 : 0,
                 door_state_name(d->state));
        }
#endif
    }

    for (int i = 0; i < ECS_MAX_ENTITIES; ++i) {
        if (!ecs_alive_idx(i)) continue;
        if ((ecs_mask[i] & CMP_MASK(CMP_DOOR)) != CMP_MASK(CMP_DOOR)) continue;
        cmp_door_t *d = &cmp_door[i];
        __typeof__(d->state) prev_state = d->state;

        int primary_total = d->primary_anim_total_ms;
        float prev_t = d->anim_time_ms;
        float dt_ms = dt * 1000.0f;
        if (d->intent_open) {
            if (d->state == DOOR_CLOSED) {
                d->anim_time_ms = 0.0f;
                d->state = DOOR_OPENING;
            } else if (d->state == DOOR_CLOSING) {
                if (primary_total > 0) {
                    float clamped = prev_t;
                    if (clamped > (float)primary_total) clamped = (float)primary_total;
                    d->anim_time_ms = (float)primary_total - clamped;
                } else {
                    d->anim_time_ms = 0.0f;
                }
                d->state = DOOR_OPENING;
            }
        } else {
            if (d->state == DOOR_OPEN) {
                d->anim_time_ms = 0.0f;
                d->state = DOOR_CLOSING;
            } else if (d->state == DOOR_OPENING) {
                if (primary_total > 0) {
                    float clamped = prev_t;
                    if (clamped > (float)primary_total) clamped = (float)primary_total;
                    d->anim_time_ms = (float)primary_total - clamped;
                } else {
                    d->anim_time_ms = 0.0f;
                }
                d->state = DOOR_CLOSING;
            }
        }

        if (d->state == DOOR_OPENING || d->state == DOOR_CLOSING) {
            d->anim_time_ms += dt_ms;
        }

        if (prev_state != d->state && d->state == DOOR_OPENING) {
            int connector_id = door_registry_find_connector_for_entity(handle_from_index(i));
            if (connector_id >= 0) {
                ecs_entity_t source = ecs_null();
                if (ecs_alive_handle(door_open_source[i])) {
                    source = door_open_source[i];
                }
                ai_hearing_emit_door_event(connector_id, source);
            }
        }

        float t_ms = d->anim_time_ms;
        bool play_forward = true;
        switch (d->state) {
            case DOOR_OPENING:
                play_forward = true;
                break;
            case DOOR_OPEN:
                play_forward = true;
                if (primary_total > 0) t_ms = (float)primary_total;
                break;
            case DOOR_CLOSING:
                play_forward = false;
                break;
            case DOOR_CLOSED:
            default:
                play_forward = true;
                t_ms = 0.0f;
                break;
        }
        if (primary_total > 0 && t_ms > (float)primary_total) {
            t_ms = (float)primary_total;
        }

        if (d->locked && d->state == DOOR_CLOSED) {
            door_apply_locked_frame(d, DOOR_LOCKED_FRAME_INDEX);
        } else {
            door_apply_state(d, t_ms, play_forward);
        }

        if (d->state == DOOR_OPENING) {
            if (primary_total == 0 || d->anim_time_ms >= (float)primary_total) {
                d->state = DOOR_OPEN;
                d->anim_time_ms = (float)primary_total;
#if DEBUG_BUILD
                if (door_registry_debug_get_logging()) {
                    LOGC(LOGCAT_DOOR, LOG_LVL_DEBUG, "%s OPEN (anim_done)", door_entity_label(i));
                }
#endif
            }
        } else if (d->state == DOOR_CLOSING) {
            if (primary_total == 0 || d->anim_time_ms >= (float)primary_total) {
                d->state = DOOR_CLOSED;
                d->anim_time_ms = 0.0f;
#if DEBUG_BUILD
                if (door_registry_debug_get_logging()) {
                    LOGC(LOGCAT_DOOR, LOG_LVL_DEBUG, "%s CLOSED (anim_done)", door_entity_label(i));
                }
#endif
            }
        }
#if DEBUG_BUILD
        if (door_registry_debug_get_logging() && prev_state != d->state
            && !(prev_state == DOOR_OPENING && d->state == DOOR_OPEN)
            && !(prev_state == DOOR_CLOSING && d->state == DOOR_CLOSED)) {
            LOGC(LOGCAT_DOOR, LOG_LVL_DEBUG,
                 "%s %s -> %s intent=%d t=%.0fms/%dms",
                 door_entity_label(i),
                 door_state_name(prev_state), door_state_name(d->state),
                 d->intent_open ? 1 : 0,
                 d->anim_time_ms, primary_total);
        }
#endif
    }

    // Update registry entries for doors whose state may have changed.
    for (int i = 0; i < ECS_MAX_ENTITIES; ++i) {
        if (!ecs_alive_idx(i)) continue;
        if ((ecs_mask[i] & CMP_MASK(CMP_DOOR)) != CMP_MASK(CMP_DOOR)) continue;
        door_registry_update_entity(handle_from_index(i));
    }
}

SYSTEMS_ADAPT_DT(sys_doors_tick_adapt, sys_doors_tick)
