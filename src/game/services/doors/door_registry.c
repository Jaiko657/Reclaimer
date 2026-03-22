#include "game/services/doors/door_registry.h"
#include "engine/world/world_areas.h"
#include "engine/ecs/core/ecs_core.h"
#include "engine/ecs/ecs_engine.h"
#include "game/ecs/ecs_game.h"

#include <math.h>
#include <string.h>
#include <stdio.h>

static door_plan_record_t g_records[WORLD_AREAS_MAX_DOORS];
static int g_record_count = 0;
static uint32_t g_semantic_gen = 0;
static int g_entity_to_connector[ECS_MAX_ENTITIES];
static bool g_ready = false;
#if DEBUG_BUILD
static bool g_door_registry_log = false;
#endif

/* Door connector offset from the door boundary into each room.
   Smaller inset keeps near/far goals closer to the threshold. */
#define DOOR_CONNECTOR_INSET_PX 10.0f

static void door_records_reset(void)
{
    memset(g_records, 0, sizeof(g_records));
    g_record_count = 0;
    g_semantic_gen = 0;
    for (int i = 0; i < ECS_MAX_ENTITIES; ++i) {
        g_entity_to_connector[i] = -1;
    }
    g_ready = false;
}

static bool parse_door_name_rooms(const char* name, room_id_t* out_a, room_id_t* out_b)
{
    if (!name || !out_a || !out_b) return false;
    int a = -1;
    int b = -1;
    if (sscanf(name, "door_entity_%d_%d", &a, &b) != 2) return false;
    if (a < 0 || b < 0) return false;
    *out_a = (room_id_t)a;
    *out_b = (room_id_t)b;
    return true;
}

static bool rooms_match_unordered(const area_door_t* d, room_id_t a, room_id_t b)
{
    if (!d) return false;
    return (d->room_a == a && d->room_b == b) || (d->room_a == b && d->room_b == a);
}

static bool connector_room_probe_point(const area_door_t* door, room_id_t room_id, float* out_x, float* out_y)
{
    if (!door || !out_x || !out_y) return false;

    // Project connector points from the north/south door boundaries:
    // same X for both sides (door center), Y offset by inset into each room side.
    const float cx = door->rect_x + door->rect_w * 0.5f;
    const float y_north = door->rect_y - DOOR_CONNECTOR_INSET_PX;
    const float y_south = door->rect_y + door->rect_h + DOOR_CONNECTOR_INSET_PX;
    const float y_candidates[] = { y_north, y_south };
    for (int i = 0; i < (int)(sizeof(y_candidates) / sizeof(y_candidates[0])); ++i) {
        const float y = y_candidates[i];
        room_id_t pr = ROOM_ID_INVALID;
        world_areas_point_kind_t pk = world_areas_room_at_point(cx, y, &pr);
        if (pk != WORLD_AREAS_POINT_IN_ROOM || pr != room_id) continue;
        *out_x = cx;
        *out_y = y;
        return true;
    }

    return false;
}

static int find_best_connector_for_entity(const world_areas_t* areas, room_id_t room_a, room_id_t room_b, float ex, float ey)
{
    int best_id = -1;
    float best_d2 = 0.0f;
    for (int i = 0; i < areas->door_count && i < WORLD_AREAS_MAX_DOORS; ++i) {
        const area_door_t* d = &areas->doors[i];
        if (!rooms_match_unordered(d, room_a, room_b)) continue;
        float cx = d->rect_x + d->rect_w * 0.5f;
        float cy = d->rect_y + d->rect_h * 0.5f;
        float dx = cx - ex;
        float dy = cy - ey;
        float d2 = dx * dx + dy * dy;
        if (best_id < 0 || d2 < best_d2) {
            best_id = i;
            best_d2 = d2;
        }
    }
    return best_id;
}

static door_plan_state_t state_from_cmp_door(const cmp_door_t* d)
{
    if (!d) return DOOR_PLAN_BLOCKED;
    if (d->locked) return DOOR_PLAN_LOCKED;
    switch (d->state) {
        case DOOR_OPEN:
            return DOOR_PLAN_OPEN;
        case DOOR_CLOSED:
        case DOOR_OPENING:
        case DOOR_CLOSING:
        default:
            return DOOR_PLAN_CLOSED_OPENABLE;
    }
}

static bool ensure_connectors_initialized(void)
{
    const world_areas_t* areas = world_areas_get();
    if (!areas) return false;
    int max = areas->door_count;
    if (max > WORLD_AREAS_MAX_DOORS) max = WORLD_AREAS_MAX_DOORS;
    for (int i = 0; i < max; ++i) {
        const area_door_t* d = &areas->doors[i];
        g_records[i] = (door_plan_record_t){
            .door_id = i,
            .connector_id = i,
            .door_entity = ecs_null(),
            .room_a = d->room_a,
            .room_b = d->room_b,
            .center_x = d->rect_x + d->rect_w * 0.5f,
            .center_y = d->rect_y + d->rect_h * 0.5f,
        };
        if (!connector_room_probe_point(d, d->room_a, &g_records[i].room_a_x, &g_records[i].room_a_y)) {
            g_records[i].room_a_x = g_records[i].center_x;
            g_records[i].room_a_y = g_records[i].center_y;
        }
        if (!connector_room_probe_point(d, d->room_b, &g_records[i].room_b_x, &g_records[i].room_b_y)) {
            g_records[i].room_b_x = g_records[i].center_x;
            g_records[i].room_b_y = g_records[i].center_y;
        }
    }
    g_record_count = max;
    g_ready = true;
    return true;
}

static void bump_generation(void)
{
    g_semantic_gen += 1;
}

void door_registry_init(void)
{
    door_records_reset();
#if DEBUG_BUILD
    g_door_registry_log = false;
#endif
}

void door_registry_shutdown(void)
{
    door_records_reset();
#if DEBUG_BUILD
    g_door_registry_log = false;
#endif
}

void door_registry_rebuild_connectors(void)
{
    door_records_reset();
    if (!ensure_connectors_initialized()) return;

    // Rebind any already-existing door entities (important for world reloads).
    for (int i = 0; i < ECS_MAX_ENTITIES; ++i) {
        if (!ecs_alive_idx(i)) continue;
        if ((ecs_mask[i] & (CMP_MASK(CMP_DOOR) | CMP_MASK(CMP_NAME) | CMP_MASK(CMP_POS)))
            != (CMP_MASK(CMP_DOOR) | CMP_MASK(CMP_NAME) | CMP_MASK(CMP_POS))) {
            continue;
        }
        door_registry_add_entity(handle_from_index(i));
    }
}

static int connector_for_entity(int entity_idx)
{
    if (entity_idx < 0 || entity_idx >= ECS_MAX_ENTITIES) return -1;
    return g_entity_to_connector[entity_idx];
}

static void assign_connector(int entity_idx, int connector_id)
{
    if (entity_idx < 0 || entity_idx >= ECS_MAX_ENTITIES) return;
    g_entity_to_connector[entity_idx] = connector_id;
}

static void clear_connector(int entity_idx)
{
    if (entity_idx < 0 || entity_idx >= ECS_MAX_ENTITIES) return;
    g_entity_to_connector[entity_idx] = -1;
}

static void update_record_from_entity(int connector_id, int idx)
{
    if (connector_id < 0 || connector_id >= g_record_count) return;
    door_plan_record_t* rec = &g_records[connector_id];
    ecs_entity_t ent = handle_from_index(idx);
    rec->door_entity = ent;
    rec->state = state_from_cmp_door(&cmp_door[idx]);
    rec->expected_open_delay_sec = (cmp_door[idx].primary_anim_total_ms > 0)
        ? (float)cmp_door[idx].primary_anim_total_ms / 1000.0f
        : 0.0f;
    if (!rec->door_entity.idx) {
        rec->semantic_gen = 0;
    }
}

void door_registry_add_entity(ecs_entity_t e)
{
    if (!door_registry_ready() || !ecs_alive_handle(e)) return;
    int idx = ent_index_checked(e);
    if (idx < 0) return;
    if (!(ecs_mask[idx] & (CMP_MASK(CMP_DOOR) | CMP_MASK(CMP_NAME) | CMP_MASK(CMP_POS)))) return;

    room_id_t room_a = ROOM_ID_INVALID;
    room_id_t room_b = ROOM_ID_INVALID;
    if (!parse_door_name_rooms(cmp_name[idx].name, &room_a, &room_b)) return;

    const world_areas_t* areas = world_areas_get();
    if (!areas) return;

    int connector_id = find_best_connector_for_entity(areas, room_a, room_b, cmp_pos[idx].x, cmp_pos[idx].y);
    if (connector_id < 0 || connector_id >= g_record_count) return;

    int prev_idx = connector_for_entity(idx);
    if (prev_idx == connector_id) {
        update_record_from_entity(connector_id, idx);
        return;
    }

    // clear previous owner if any
    if (prev_idx >= 0 && prev_idx < g_record_count) {
        if (g_records[prev_idx].door_entity.idx == e.idx && g_records[prev_idx].door_entity.gen == e.gen) {
            g_records[prev_idx].door_entity = ecs_null();
        }
    }

    assign_connector(idx, connector_id);
    door_plan_record_t* rec = &g_records[connector_id];
    ecs_entity_t prev_ent = rec->door_entity;
    rec->door_entity = e;
    rec->state = state_from_cmp_door(&cmp_door[idx]);
    rec->expected_open_delay_sec = (cmp_door[idx].primary_anim_total_ms > 0)
        ? (float)cmp_door[idx].primary_anim_total_ms / 1000.0f
        : 0.0f;
    if (prev_ent.idx != e.idx || prev_ent.gen != e.gen) {
        bump_generation();
        rec->semantic_gen = g_semantic_gen;
    }
}

void door_registry_remove_entity(ecs_entity_t e)
{
    if (!door_registry_ready()) return;
    int idx = ent_index_checked(e);
    if (idx < 0) return;
    int connector_id = connector_for_entity(idx);
    if (connector_id < 0 || connector_id >= g_record_count) return;
    door_plan_record_t* rec = &g_records[connector_id];
    if (rec->door_entity.idx == e.idx && rec->door_entity.gen == e.gen) {
        rec->door_entity = ecs_null();
        bump_generation();
    }
    clear_connector(idx);
}

void door_registry_update_entity(ecs_entity_t e)
{
    if (!door_registry_ready() || !ecs_alive_handle(e)) return;
    int idx = ent_index_checked(e);
    if (idx < 0) return;
    int connector_id = connector_for_entity(idx);
    if (connector_id < 0 || connector_id >= g_record_count) return;

    door_plan_record_t* rec = &g_records[connector_id];
    door_plan_state_t new_state = state_from_cmp_door(&cmp_door[idx]);
    float new_delay = (cmp_door[idx].primary_anim_total_ms > 0)
        ? (float)cmp_door[idx].primary_anim_total_ms / 1000.0f
        : 0.0f;

    if (new_state != rec->state || new_delay != rec->expected_open_delay_sec) {
        rec->state = new_state;
        rec->expected_open_delay_sec = new_delay;
        bump_generation();
        rec->semantic_gen = g_semantic_gen;
    }
}

bool door_registry_get(int connector_id, door_plan_record_t* out)
{
    if (!door_registry_ready()) return false;
    if (connector_id < 0 || connector_id >= g_record_count) return false;
    if (out) *out = g_records[connector_id];
    return true;
}

int door_registry_find_connector_for_entity(ecs_entity_t e)
{
    if (!door_registry_ready() || !ecs_alive_handle(e)) return -1;
    int idx = ent_index_checked(e);
    if (idx < 0) return -1;
    return connector_for_entity(idx);
}

void door_registry_format_connector(int connector_id, char* buf, size_t buf_sz)
{
    if (!buf || buf_sz == 0) return;
    buf[0] = '\0';
    if (connector_id < 0) {
        snprintf(buf, buf_sz, "conn=-");
        return;
    }
    door_plan_record_t rec;
    if (!door_registry_get(connector_id, &rec)) {
        snprintf(buf, buf_sz, "conn=%d", connector_id);
        return;
    }
    int ei = ent_index_checked(rec.door_entity);
    if (ei >= 0 && (ecs_mask[ei] & CMP_MASK(CMP_NAME)) && cmp_name[ei].name[0]) {
        snprintf(buf, buf_sz, "conn=%d %s", connector_id, cmp_name[ei].name);
    } else {
        snprintf(buf, buf_sz, "conn=%d rooms=%d-%d",
                 connector_id, (int)rec.room_a, (int)rec.room_b);
    }
}

const char* door_registry_plan_state_str(door_plan_state_t s)
{
    switch (s) {
        case DOOR_PLAN_OPEN:            return "OPEN";
        case DOOR_PLAN_CLOSED_OPENABLE: return "CLOS";
        case DOOR_PLAN_LOCKED:          return "LOCK";
        case DOOR_PLAN_BLOCKED:         return "BLKD";
        default:                        return "?";
    }
}

bool door_registry_connector_center(int connector_id, float* out_x, float* out_y)
{
    door_plan_record_t rec;
    if (!door_registry_get(connector_id, &rec) || !out_x || !out_y) return false;
    *out_x = rec.center_x;
    *out_y = rec.center_y;
    return true;
}

bool door_registry_connector_room_point(int connector_id, room_id_t room_id, float* out_x, float* out_y)
{
    door_plan_record_t rec;
    if (!door_registry_get(connector_id, &rec) || !out_x || !out_y) return false;

    if (room_id == rec.room_a) {
        *out_x = rec.room_a_x;
        *out_y = rec.room_a_y;
        return true;
    }
    if (room_id == rec.room_b) {
        *out_x = rec.room_b_x;
        *out_y = rec.room_b_y;
        return true;
    }
    return false;
}

void door_registry_set_room_doors_locked(room_id_t room_id, bool locked)
{
    if (!door_registry_ready()) return;
    for (int i = 0; i < g_record_count; ++i) {
        door_plan_record_t* rec = &g_records[i];
        if (rec->room_a != room_id && rec->room_b != room_id) continue;
        ecs_entity_t e = rec->door_entity;
        int idx = ent_index_checked(e);
        if (idx < 0 || !ecs_alive_handle(e)) continue;
        if (!(ecs_mask[idx] & CMP_MASK(CMP_DOOR))) continue;
        cmp_door[idx].locked = locked;
        door_registry_update_entity(e);
    }
}

bool door_registry_ready(void)
{
    return g_ready;
}

int door_registry_count(void)
{
    return g_record_count;
}

uint32_t door_registry_semantic_generation(void)
{
    return g_semantic_gen;
}

#if DEBUG_BUILD
void door_registry_debug_set_logging(bool v)
{
    g_door_registry_log = v;
}

bool door_registry_debug_get_logging(void)
{
    return g_door_registry_log;
}
#endif
