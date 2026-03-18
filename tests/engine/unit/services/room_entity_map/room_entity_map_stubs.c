#include "room_entity_map_stubs.h"

#include "engine/ecs/ecs.h"
#include "engine/ecs/ecs_engine.h"
#include "engine/ecs/core/ecs_engine_components.h"
#include "engine/world/world_areas.h"
#include "engine/debug/debug_commands/debug_command_registry.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

ComponentMask ecs_mask[ECS_MAX_ENTITIES];
uint32_t ecs_gen[ECS_MAX_ENTITIES];
uint32_t ecs_next_gen[ECS_MAX_ENTITIES];
cmp_position_t cmp_pos[ECS_MAX_ENTITIES];

ecs_component_t CMP_POS = 0;

static world_areas_t g_areas;
static bool g_world_ready = false;
static area_door_t g_door;
static bool g_has_door = false;
static room_id_t g_room_at_point = ROOM_ID_INVALID;
static world_areas_point_kind_t g_point_kind = WORLD_AREAS_POINT_NOT_READY;
static char g_last_dbgcmd_name[64];
static dbgcmd_run_fn g_last_dbgcmd_run = NULL;
static char g_dbg_output[1024];

void room_entity_map_stub_reset_world(void)
{
    g_areas = (world_areas_t){0};
    g_world_ready = false;
    g_has_door = false;
    g_room_at_point = ROOM_ID_INVALID;
    g_point_kind = WORLD_AREAS_POINT_NOT_READY;
    memset(g_last_dbgcmd_name, 0, sizeof(g_last_dbgcmd_name));
    g_last_dbgcmd_run = NULL;
    g_dbg_output[0] = '\0';
}

void room_entity_map_stub_set_ready(int room_count)
{
    g_world_ready = true;
    g_areas.room_count = room_count;
}

void room_entity_map_stub_set_room_lookup(world_areas_point_kind_t kind, room_id_t room_id)
{
    g_point_kind = kind;
    g_room_at_point = room_id;
}

void room_entity_map_stub_set_door(room_id_t room_a, room_id_t room_b)
{
    g_has_door = true;
    g_door.room_a = room_a;
    g_door.room_b = room_b;
}

void room_entity_map_stub_clear_door(void)
{
    g_has_door = false;
}

void room_entity_map_stub_set_room_id(int idx, room_id_t room_id)
{
    if (idx < 0 || idx >= WORLD_AREAS_MAX_ROOMS) return;
    if (idx >= g_areas.room_count) g_areas.room_count = idx + 1;
    g_areas.rooms[idx].id = room_id;
}

void room_entity_map_stub_reset_debug_cmds(void)
{
    memset(g_last_dbgcmd_name, 0, sizeof(g_last_dbgcmd_name));
    g_last_dbgcmd_run = NULL;
    g_dbg_output[0] = '\0';
}

const char* room_entity_map_stub_get_last_registered_cmd(void)
{
    return g_last_dbgcmd_name;
}

room_entity_map_stub_dbg_run_fn room_entity_map_stub_get_last_registered_run(void)
{
    return g_last_dbgcmd_run;
}

void room_entity_map_stub_clear_debug_log(void)
{
    g_dbg_output[0] = '\0';
}

const char* room_entity_map_stub_debug_log(void)
{
    return g_dbg_output;
}

bool ecs_alive_idx(int i)
{
    if (i < 0 || i >= ECS_MAX_ENTITIES) return false;
    return ecs_gen[i] != 0;
}

const world_areas_t* world_areas_get(void)
{
    return g_world_ready ? &g_areas : NULL;
}

const area_door_t* world_areas_door_at_point(float wx, float wy)
{
    (void)wx;
    (void)wy;
    return g_has_door ? &g_door : NULL;
}

world_areas_point_kind_t world_areas_room_at_point(float wx, float wy, room_id_t* out_room)
{
    (void)wx;
    (void)wy;
    if (out_room) *out_room = g_room_at_point;
    return g_point_kind;
}

void dbgcmd_register_run(const char* name, dbgcmd_run_fn fn)
{
    snprintf(g_last_dbgcmd_name, sizeof(g_last_dbgcmd_name), "%s", name ? name : "");
    g_last_dbgcmd_run = fn;
}

void dbgcmd_replyf(const char* fmt, ...)
{
    size_t len = strlen(g_dbg_output);
    if (len >= sizeof(g_dbg_output) - 1) return;

    va_list ap;
    va_start(ap, fmt);
    vsnprintf(g_dbg_output + len, sizeof(g_dbg_output) - len, fmt, ap);
    va_end(ap);
}
