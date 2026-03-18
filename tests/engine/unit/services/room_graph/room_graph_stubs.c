#include "room_graph_stubs.h"

#include <stdio.h>
#include <string.h>
#include <stdarg.h>

typedef struct {
    char name[64];
    dbgcmd_run_fn fn;
} run_cmd_slot_t;

static world_areas_t g_world;
static bool g_world_present = false;

static int g_log_count = 0;
static char g_last_log[ROOM_GRAPH_STUB_LOG_BUFFER_CAP];

static run_cmd_slot_t g_run_cmds[ROOM_GRAPH_STUB_MAX_REGISTERED_RUN_CMDS];
static int g_run_cmd_count = 0;

static char g_reply_text[ROOM_GRAPH_STUB_REPLY_BUFFER_CAP];

void room_graph_stub_reset(void)
{
    memset(&g_world, 0, sizeof(g_world));
    g_world_present = false;

    g_log_count = 0;
    memset(g_last_log, 0, sizeof(g_last_log));

    g_run_cmd_count = 0;
    memset(g_run_cmds, 0, sizeof(g_run_cmds));

    memset(g_reply_text, 0, sizeof(g_reply_text));
}

world_areas_t* room_graph_stub_world_mut(void)
{
    g_world_present = true;
    return &g_world;
}

void room_graph_stub_set_world_present(bool present)
{
    g_world_present = present;
}

int room_graph_stub_add_room(int room_id, float x, float y, float w, float h, area_room_type_t type)
{
    if (g_world.room_count >= WORLD_AREAS_MAX_ROOMS) return -1;
    area_room_t* room = &g_world.rooms[g_world.room_count++];
    memset(room, 0, sizeof(*room));
    room->id = room_id;
    room->bounds_x = x;
    room->bounds_y = y;
    room->bounds_w = w;
    room->bounds_h = h;
    room->meta.type = type;
    return g_world.room_count - 1;
}

int room_graph_stub_add_door(int room_a, int room_b)
{
    if (g_world.door_count >= WORLD_AREAS_MAX_DOORS) return -1;
    area_door_t* door = &g_world.doors[g_world.door_count++];
    memset(door, 0, sizeof(*door));
    door->room_a = room_a;
    door->room_b = room_b;
    return g_world.door_count - 1;
}

const char* room_graph_stub_last_log(void)
{
    return g_last_log;
}

int room_graph_stub_log_count(void)
{
    return g_log_count;
}

int room_graph_stub_registered_run_count(void)
{
    return g_run_cmd_count;
}

const char* room_graph_stub_registered_run_name(int idx)
{
    if (idx < 0 || idx >= g_run_cmd_count) return NULL;
    return g_run_cmds[idx].name;
}

bool room_graph_stub_invoke_run(const char* name, const char* args)
{
    for (int i = 0; i < g_run_cmd_count; ++i) {
        if (strcmp(g_run_cmds[i].name, name) == 0) {
            g_run_cmds[i].fn(args);
            return true;
        }
    }
    return false;
}

const char* room_graph_stub_reply_text(void)
{
    return g_reply_text;
}

void room_graph_stub_clear_reply_text(void)
{
    g_reply_text[0] = '\0';
}

const world_areas_t* world_areas_get(void)
{
    return g_world_present ? &g_world : NULL;
}

const area_room_t* world_areas_room_by_id(room_id_t room_id)
{
    if (!g_world_present) return NULL;
    for (int i = 0; i < g_world.room_count; ++i) {
        if (g_world.rooms[i].id == room_id) return &g_world.rooms[i];
    }
    return NULL;
}

bool log_would_log(log_level_t lvl)
{
    (void)lvl;
    return true;
}

void log_msg(log_level_t lvl, const log_cat_t* cat, const char* fmt, ...)
{
    (void)lvl;
    (void)cat;
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(g_last_log, sizeof(g_last_log), fmt, ap);
    va_end(ap);
    g_log_count++;
}

void dbgcmd_register_run(const char* name, dbgcmd_run_fn fn)
{
    if (!name || !fn) return;
    if (g_run_cmd_count >= ROOM_GRAPH_STUB_MAX_REGISTERED_RUN_CMDS) return;
    run_cmd_slot_t* slot = &g_run_cmds[g_run_cmd_count++];
    snprintf(slot->name, sizeof(slot->name), "%s", name);
    slot->fn = fn;
}

void dbgcmd_replyf(const char* fmt, ...)
{
    va_list ap;
    char line[256];
    size_t len = strlen(g_reply_text);

    va_start(ap, fmt);
    vsnprintf(line, sizeof(line), fmt, ap);
    va_end(ap);

    if (len >= sizeof(g_reply_text) - 1) return;
    snprintf(g_reply_text + len, sizeof(g_reply_text) - len, "%s", line);
}
