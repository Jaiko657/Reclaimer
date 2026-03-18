#pragma once

#include <stdbool.h>
#include <stddef.h>

#include "engine/debug/debug_commands/debug_command_registry.h"
#include "engine/world/world_areas.h"
#include "engine/core/logger/logger.h"

#define ROOM_GRAPH_STUB_MAX_REGISTERED_RUN_CMDS 32
#define ROOM_GRAPH_STUB_REPLY_BUFFER_CAP 8192
#define ROOM_GRAPH_STUB_LOG_BUFFER_CAP 4096

void room_graph_stub_reset(void);

world_areas_t* room_graph_stub_world_mut(void);
void room_graph_stub_set_world_present(bool present);
int room_graph_stub_add_room(int room_id, float x, float y, float w, float h, area_room_type_t type);
int room_graph_stub_add_door(int room_a, int room_b);

const char* room_graph_stub_last_log(void);
int room_graph_stub_log_count(void);

int room_graph_stub_registered_run_count(void);
const char* room_graph_stub_registered_run_name(int idx);
bool room_graph_stub_invoke_run(const char* name, const char* args);

const char* room_graph_stub_reply_text(void);
void room_graph_stub_clear_reply_text(void);
