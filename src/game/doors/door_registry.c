#include "game/doors/door_registry.h"
#include "engine/world/world_areas.h"
#include "engine/ecs/ecs_core.h"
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

static bool parse_door_name_rooms(const char* name, int* out_a, int* out_b)
{
    if (!name || !out_a || !out_b) return false;
    int a = -1;
    int b = -1;
    if (sscanf(name, "door_entity_%d_%d", &a, &b) != 2) return false;
    if (a < 0 || b < 0) return false;
    *out_a = a;
    *out_b = b;
    return true;
}

static bool rooms_match_unordered(const area_door_t* d, int a, int b)
{
    if (!d) return false;
    return (d->room_a == a && d->room_b == b) || (d->room_a == b && d->room_b == a);
}

static int find_best_connector_for_entity(const world_areas_t* areas, int room_a, int room_b, float ex, float ey)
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
        };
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
}

void door_registry_shutdown(void)
{
    door_records_reset();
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

    int room_a = -1;
    int room_b = -1;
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
