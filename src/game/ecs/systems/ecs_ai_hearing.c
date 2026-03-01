#include "game/ecs/ecs_game.h"
#include "game/navigation/location_point.h"

#include "engine/app/engine_scheduler/engine_scheduler.h"
#include "engine/ecs/ecs_core.h"
#include "engine/services/room_entity_map/room_entity_map.h"
#include "engine/services/room_graph/room_graph.h"
#include "engine/world/world_areas.h"
#include "game/doors/door_registry.h"
#include "game/debug/overlays/game_debug_ai_hearing_overlay.h"
#include "game/perception/perception_debug.h"

#include <math.h>

enum { AI_HEARING_EVENT_MAX = 64 };

typedef enum {
    HEARING_EVENT_NONE = 0,
    HEARING_EVENT_NOISE,
    HEARING_EVENT_DOOR,
} hearing_event_kind_t;

typedef struct {
    hearing_event_kind_t kind;
    float x;
    float y;
    location_area_t source_area;
    int   room_hops;
} hearing_noise_event_t;

typedef struct {
    hearing_event_kind_t kind;
    int connector_id;
} hearing_door_event_t;

typedef union {
    hearing_event_kind_t kind;
    hearing_noise_event_t noise;
    hearing_door_event_t door;
} hearing_event_t;

static hearing_event_t g_hearing_events[AI_HEARING_EVENT_MAX];
static int g_hearing_event_count = 0;

#if DEBUG_BUILD
static const char* hearing_event_kind_name(hearing_event_kind_t kind)
{
    switch (kind) {
        case HEARING_EVENT_NOISE: return "noise";
        case HEARING_EVENT_DOOR:  return "door";
        default:                  return "none";
    }
}
#endif

static room_id_t resolve_room_from_area(location_area_t loc)
{
    if (loc.type == LOCATION_AREA_TYPE_ROOM && loc.room.room_id >= 0) {
        return loc.room.room_id;
    }
    if (loc.type == LOCATION_AREA_TYPE_DOOR) {
        /* Doorway sounds resolve to room_a to avoid 2-root BFS + reconciliation. */
        return loc.door.room_a;
    }
    return ROOM_ID_INVALID;
}

static bool location_area_overlaps_room(location_area_t loc, room_id_t room_id)
{
    if (room_id < 0) return false;
    if (loc.type == LOCATION_AREA_TYPE_ROOM) {
        return (loc.room.room_id == room_id);
    }
    if (loc.type == LOCATION_AREA_TYPE_DOOR) {
        return (loc.door.room_a == room_id || loc.door.room_b == room_id);
    }
    return false;
}

static float effective_range(float hearing_range, float event_radius)
{
    if (event_radius > 0.0f && hearing_range > 0.0f) {
        return (hearing_range < event_radius) ? hearing_range : event_radius;
    }
    if (event_radius > 0.0f) return event_radius;
    return hearing_range;
}

static bool in_range(float ax, float ay, float bx, float by, float range)
{
    if (range <= 0.0f) return true;
    float dx = ax - bx;
    float dy = ay - by;
    return (dx * dx + dy * dy) <= range * range;
}

void ai_hearing_emit_noise(float x, float y, location_area_t source_area,
                           int noise_room_hops)
{
    if (g_hearing_event_count >= AI_HEARING_EVENT_MAX) return;
    g_hearing_events[g_hearing_event_count++] = (hearing_event_t){
        .noise = {
            .kind = HEARING_EVENT_NOISE,
            .x = x,
            .y = y,
            .source_area = source_area,
            .room_hops = noise_room_hops,
        }
    };
#if DEBUG_BUILD
    int source_room = (int)location_area_room_for_graph(&source_area);
    PERCEPTION_LOG(PERCEPTION_LOG_HEARING_QUEUE,
                   "perception/global_queue/hearing: enqueue noise at (%.0f,%.0f) source_room=%d hops=%d global_count=%d\n",
                   x, y, source_room, noise_room_hops, g_hearing_event_count);
#endif
}

void ai_hearing_emit_door_event(int connector_id)
{
    if (g_hearing_event_count >= AI_HEARING_EVENT_MAX) return;
    g_hearing_events[g_hearing_event_count++] = (hearing_event_t){
        .door = {
            .kind = HEARING_EVENT_DOOR,
            .connector_id = connector_id,
        }
    };
    PERCEPTION_LOG(PERCEPTION_LOG_HEARING_QUEUE,
                   "perception/global_queue/hearing: enqueue door connector=%d global_count=%d\n",
                   connector_id, g_hearing_event_count);
}

static bool door_center_for_connector(int connector_id, float* out_x, float* out_y)
{
    const world_areas_t* areas = world_areas_get();
    if (!areas || connector_id < 0 || connector_id >= areas->door_count) return false;
    const area_door_t* d = &areas->doors[connector_id];
    if (out_x) *out_x = d->rect_x + d->rect_w * 0.5f;
    if (out_y) *out_y = d->rect_y + d->rect_h * 0.5f;
    return true;
}

static bool door_rooms_for_connector(int connector_id, room_id_t* out_a, room_id_t* out_b)
{
    const world_areas_t* areas = world_areas_get();
    if (!areas || connector_id < 0 || connector_id >= areas->door_count) return false;
    const area_door_t* d = &areas->doors[connector_id];
    if (out_a) *out_a = d->room_a;
    if (out_b) *out_b = d->room_b;
    return true;
}

static void process_door_event(const hearing_door_event_t* door_ev)
{
    if (!door_ev) return;

    for (int idx = 0; idx < ECS_MAX_ENTITIES; ++idx) {
        if (!ecs_alive_idx(idx)) continue;
        const ComponentMask req =
            CMP_MASK(CMP_AI_HEARING) | CMP_MASK(CMP_POS) | CMP_MASK(CMP_PERCEPTION_INBOX);
        if ((ecs_mask[idx] & req) != req) continue;
        if (ecs_empable_is_disabled_idx(idx)) continue;

        if (!cmp_ai_hearing[idx].hear_doors) continue;

        float ax = cmp_pos[idx].x;
        float ay = cmp_pos[idx].y;
        location_area_t ai_loc = world_areas_location_at_point(ax, ay);
        room_id_t ai_room = resolve_room_from_area(ai_loc);

        room_id_t room_a = ROOM_ID_INVALID;
        room_id_t room_b = ROOM_ID_INVALID;
        if (!door_rooms_for_connector(door_ev->connector_id, &room_a, &room_b)) {
            continue;
        }

        float door_x = 0.0f, door_y = 0.0f;
        if (!door_center_for_connector(door_ev->connector_id, &door_x, &door_y)) {
            continue;
        }

        float door_range = effective_range(cmp_ai_hearing[idx].hearing_range,
                                           cmp_ai_hearing[idx].hear_doors_radius);
        if (!in_range(ax, ay, door_x, door_y, door_range)) continue;

        room_id_t target_room = ROOM_ID_INVALID;
        if (ai_room == room_a) {
            target_room = room_b;
        } else if (ai_room == room_b) {
            target_room = room_a;
        } else {
            float axa = 0.0f, aya = 0.0f;
            float axb = 0.0f, ayb = 0.0f;
            bool has_a = door_registry_connector_room_point(door_ev->connector_id, room_a, &axa, &aya);
            bool has_b = door_registry_connector_room_point(door_ev->connector_id, room_b, &axb, &ayb);
            if (!has_a) { axa = door_x; aya = door_y; }
            if (!has_b) { axb = door_x; ayb = door_y; }
            float dxa = ax - axa;
            float dya = ay - aya;
            float dxb = ax - axb;
            float dyb = ay - ayb;
            float da2 = dxa * dxa + dya * dya;
            float db2 = dxb * dxb + dyb * dyb;
            target_room = (da2 <= db2) ? room_a : room_b;
        }

        if (target_room >= 0) {
            game_debug_ai_hearing_overlay_mark_door(door_ev->connector_id);
            perception_event_t ev = {0};
            ev.sound_door.type         = PERCEPT_EVENT_SOUND_DOOR;
            ev.sound_door.connector_id = door_ev->connector_id;
            ev.sound_door.location     = (location_point_t){
                .area = {
                    .door = { .type  = LOCATION_AREA_TYPE_DOOR,
                              .room_a = room_a,
                              .room_b = room_b }
                },
                .has_position = true,
                .x = door_x,
                .y = door_y,
            };
#if DEBUG_BUILD
            bool pushed = cmp_perception_inbox_push(idx, &ev);
            PERCEPTION_LOG(PERCEPTION_LOG_HEARING_QUEUE,
                           "perception/global_queue/hearing: dispatch door connector=%d -> entity_inbox listener=%d pushed=%d\n",
                           door_ev->connector_id, idx, pushed ? 1 : 0);
#else
            cmp_perception_inbox_push(idx, &ev);
#endif
        }
    }
}

static void process_noise_event(const hearing_noise_event_t* noise)
{
    if (!noise) return;
    location_area_t source_area = noise->source_area;
    room_id_t source_room = resolve_room_from_area(source_area);

    if (noise->room_hops == 0 && source_room >= 0) {
        const room_entity_list_t* list = room_entity_map_get(source_room);
        if (list) {
            for (int i = 0; i < list->count; ++i) {
                int idx = list->entity_idx[i];
                if (!ecs_alive_idx(idx)) continue;
                const ComponentMask req =
                    CMP_MASK(CMP_AI_HEARING) | CMP_MASK(CMP_AI_STATE) |
                    CMP_MASK(CMP_POS) | CMP_MASK(CMP_PERCEPTION_INBOX);
                if ((ecs_mask[idx] & req) != req) continue;
                if (ecs_empable_is_disabled_idx(idx)) continue;

                float ax = cmp_pos[idx].x;
                float ay = cmp_pos[idx].y;
                location_area_t ai_loc = world_areas_location_at_point(ax, ay);
                if (!location_area_overlaps_room(ai_loc, source_room)) continue;

                if (!in_range(ax, ay, noise->x, noise->y,
                              cmp_ai_hearing[idx].hearing_range)) {
                    continue;
                }

                perception_event_t ev = {0};
                ev.sound_noise.type          = PERCEPT_EVENT_SOUND_NOISE;
                ev.sound_noise.location      = location_point_room_only(source_room);
                ev.sound_noise.source_entity = ecs_null();
#if DEBUG_BUILD
                bool pushed = cmp_perception_inbox_push(idx, &ev);
                PERCEPTION_LOG(PERCEPTION_LOG_HEARING_QUEUE,
                               "perception/global_queue/hearing: dispatch noise room=%d -> entity_inbox listener=%d pushed=%d\n",
                               (int)source_room, idx, pushed ? 1 : 0);
#else
                cmp_perception_inbox_push(idx, &ev);
#endif
            }
            return;
        }
    }

    for (int idx = 0; idx < ECS_MAX_ENTITIES; ++idx) {
        if (!ecs_alive_idx(idx)) continue;
        const ComponentMask req =
            CMP_MASK(CMP_AI_HEARING) | CMP_MASK(CMP_POS) | CMP_MASK(CMP_PERCEPTION_INBOX);
        if ((ecs_mask[idx] & req) != req) continue;
        if (ecs_empable_is_disabled_idx(idx)) continue;

        float ax = cmp_pos[idx].x;
        float ay = cmp_pos[idx].y;
        location_area_t ai_loc = world_areas_location_at_point(ax, ay);
        room_id_t ai_room = resolve_room_from_area(ai_loc);

        bool heard = false;
        int heard_door_id = -1;

        if (source_room >= 0 && ai_room >= 0) {
            if (ai_room == source_room) {
                heard = in_range(ax, ay, noise->x, noise->y,
                                 cmp_ai_hearing[idx].hearing_range);
            } else {
                if (!room_graph_ready()) continue;
                if (noise->room_hops >= 0 &&
                    room_graph_distance(ai_room, source_room) > noise->room_hops) {
                    continue;
                }

                room_graph_route_t route = {0};
                if (!room_graph_find_route(ai_room, source_room, &route) ||
                    route.count < 2) {
                    continue;
                }

                int connector_id = route.steps[1].connector_id;
                float door_x = 0.0f, door_y = 0.0f;
                if (!door_center_for_connector(connector_id, &door_x, &door_y)) {
                    continue;
                }

                heard = in_range(ax, ay, door_x, door_y,
                                 cmp_ai_hearing[idx].hearing_range);
                if (heard) heard_door_id = connector_id;
            }
        } else {
            heard = in_range(ax, ay, noise->x, noise->y,
                             cmp_ai_hearing[idx].hearing_range);
        }

        if (heard) {
            if (heard_door_id >= 0) {
                game_debug_ai_hearing_overlay_mark_door(heard_door_id);
            }
            room_id_t target_room = (source_room >= 0) ? source_room : ai_room;
            perception_event_t ev = {0};
            ev.sound_noise.type          = PERCEPT_EVENT_SOUND_NOISE;
            ev.sound_noise.location      = location_point_room_only(target_room);
            ev.sound_noise.source_entity = ecs_null();
#if DEBUG_BUILD
            bool pushed = cmp_perception_inbox_push(idx, &ev);
            PERCEPTION_LOG(PERCEPTION_LOG_HEARING_QUEUE,
                           "perception/global_queue/hearing: dispatch noise target_room=%d -> entity_inbox listener=%d pushed=%d\n",
                           (int)target_room, idx, pushed ? 1 : 0);
#else
            cmp_perception_inbox_push(idx, &ev);
#endif
        }
    }
}

static void sys_ai_hearing_impl(float dt)
{
    (void)dt;
    if (g_hearing_event_count <= 0) return;

    for (int n = 0; n < g_hearing_event_count; ++n) {
        const hearing_event_t* ev = &g_hearing_events[n];
        if (ev->kind == HEARING_EVENT_NONE) continue;
        PERCEPTION_LOG(PERCEPTION_LOG_HEARING_QUEUE,
                       "perception/global_queue/hearing: handle event %d/%d kind=%s\n",
                       n + 1, g_hearing_event_count, hearing_event_kind_name(ev->kind));

        if (ev->kind == HEARING_EVENT_NOISE) {
            process_noise_event(&ev->noise);
            continue;
        }
        if (ev->kind == HEARING_EVENT_DOOR) {
            process_door_event(&ev->door);
            continue;
        }
    }

    g_hearing_event_count = 0;
}

SYSTEMS_ADAPT_DT(sys_ai_hearing_adapt, sys_ai_hearing_impl)
