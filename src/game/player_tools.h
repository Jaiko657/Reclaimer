#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "engine/ecs/ecs.h"
#include "engine/core/input/input.h"

typedef enum {
    PLAYER_TOOL_GRAV_GUN = 0,
    PLAYER_TOOL_EMP,
    PLAYER_TOOL_NOISEMAKER,
    PLAYER_TOOL_COUNT
} player_tool_id_t;

typedef enum {
    PLAYER_TOOL_METER_NONE = 0,
    PLAYER_TOOL_METER_CHARGE,
    PLAYER_TOOL_METER_COUNT,
} player_tool_meter_kind_t;

typedef struct {
    player_tool_id_t id;
    const char* label;
    const char* short_label;
    char detail[24];
    bool unlocked;
    player_tool_meter_kind_t meter_kind;
    float meter_value;
    float meter_max;
    int count;
} player_tool_view_t;

typedef struct {
    bool visible;
    float radius;
    float hold_ratio;
} player_tool_emp_preview_t;

void player_tools_init(void);
void player_tools_shutdown(void);
void player_tools_reset(void);
void player_tools_handle_input(const input_t* in);

player_tool_id_t player_tools_selected(void);
bool player_tools_is_selected(player_tool_id_t tool);
bool player_tools_get_view(player_tool_id_t tool, player_tool_view_t* out_view);

int  player_tools_noisemaker_delay_seconds(void);
int  player_tools_noisemaker_room_hops(void);
int  player_tools_noisemaker_count(void);
bool player_tools_noisemaker_has_any(void);
void player_tools_noisemaker_cycle_delay(void);
void player_tools_noisemaker_cycle_room_hops(void);
void player_tools_noisemaker_consume_one(void);
void player_tools_noisemaker_add_one(void);

/* Scan the world for CMP_NOISE_MAKER entities, add them to the carried
 * count, and destroy the entities. Call before a hub→level transition so
 * thumpers dropped in the hub return to inventory. */
void player_tools_noisemaker_gather_world(void);

float player_tools_emp_charge_value(void);
float player_tools_emp_charge_max(void);
bool player_tools_emp_is_holding(void);
void player_tools_emp_tick(float dt);
bool player_tools_emp_can_begin_hold(void);
void player_tools_emp_begin_hold(void);
void player_tools_emp_cancel_hold(void);
void player_tools_emp_update_hold(float dt);
bool player_tools_emp_release(float* out_radius);
bool player_tools_emp_get_preview(player_tool_emp_preview_t* out_preview);
