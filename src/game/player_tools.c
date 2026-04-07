#include "game/player_tools.h"

#include <stdio.h>

#include "engine/ecs/core/ecs_core.h"
#include "engine/services/toast/toast.h"
#include "game/ecs/ecs_game.h"
#include "game/ecs/helpers/ecs_ui_helpers.h"
#include "game/game_actions.h"

#define PLAYER_TOOLS_NOISEMAKER_START_COUNT 1

typedef struct {
    player_tool_id_t selected;
    float emp_charge;
    float emp_max_charge;
    float emp_recharge_rate;
    bool emp_holding;
    float emp_hold_time;
    float emp_preview_radius;
    uint8_t noisemaker_delay_idx;
    uint8_t noisemaker_room_hops_idx;
    int noisemaker_count;
    bool initialized;
} player_tools_state_t;

static const int NOISEMAKER_DELAY_CHOICES[] = { 1, 3, 5 };
static const int NOISEMAKER_ROOM_HOPS_CHOICES[] = { 1, 2, 3 };
static const float EMP_MIN_RADIUS = 24.0f;
static const float EMP_MAX_RADIUS = 128.0f;
static const float EMP_MIN_HOLD_SEC = 0.15f;
static const float EMP_MAX_HOLD_SEC = 1.15f;

static player_tools_state_t g_player_tools = {
    .selected = PLAYER_TOOL_GRAV_GUN,
    .emp_charge = 1.0f,
    .emp_max_charge = 1.0f,
    .emp_recharge_rate = 0.18f,
    .emp_holding = false,
    .emp_hold_time = 0.0f,
    .emp_preview_radius = EMP_MIN_RADIUS,
    .noisemaker_delay_idx = 1,
    .noisemaker_room_hops_idx = 0,
    .noisemaker_count = PLAYER_TOOLS_NOISEMAKER_START_COUNT,
    .initialized = false,
};

static const char* tool_label(player_tool_id_t tool)
{
    switch (tool) {
        case PLAYER_TOOL_GRAV_GUN:   return "Grav Gun";
        case PLAYER_TOOL_EMP:        return "EMP";
        case PLAYER_TOOL_NOISEMAKER: return "Thumper";
        case PLAYER_TOOL_COUNT:      break;
    }
    return "Unknown";
}

static const char* tool_short_label(player_tool_id_t tool)
{
    switch (tool) {
        case PLAYER_TOOL_GRAV_GUN:   return "GRAV";
        case PLAYER_TOOL_EMP:        return "EMP";
        case PLAYER_TOOL_NOISEMAKER: return "THUMP";
        case PLAYER_TOOL_COUNT:      break;
    }
    return "?";
}

static bool tool_unlocked(player_tool_id_t tool)
{
    switch (tool) {
        case PLAYER_TOOL_GRAV_GUN:
        case PLAYER_TOOL_EMP:
        case PLAYER_TOOL_NOISEMAKER:
            return true;
        case PLAYER_TOOL_COUNT:
            break;
    }
    return false;
}

static void select_tool(player_tool_id_t tool)
{
    if (tool < 0 || tool >= PLAYER_TOOL_COUNT) return;
    if (!tool_unlocked(tool)) return;
    if (g_player_tools.selected == tool) return;
    g_player_tools.selected = tool;
    ui_toast(0.8f, "Selected: %s", tool_label(tool));
}

void player_tools_init(void)
{
    g_player_tools.selected = PLAYER_TOOL_GRAV_GUN;
    g_player_tools.emp_charge = 1.0f;
    g_player_tools.emp_max_charge = 1.0f;
    g_player_tools.emp_recharge_rate = 0.18f;
    g_player_tools.emp_holding = false;
    g_player_tools.emp_hold_time = 0.0f;
    g_player_tools.emp_preview_radius = EMP_MIN_RADIUS;
    g_player_tools.noisemaker_delay_idx = 1;
    g_player_tools.noisemaker_room_hops_idx = 0;
    g_player_tools.noisemaker_count = PLAYER_TOOLS_NOISEMAKER_START_COUNT;
    g_player_tools.initialized = true;
}

void player_tools_shutdown(void)
{
    g_player_tools.selected = PLAYER_TOOL_GRAV_GUN;
    g_player_tools.emp_holding = false;
    g_player_tools.initialized = false;
}

/* Called from game_scene_did_load on every scene load. Resets transient
 * input state only — persistent inventory (noisemaker count, later: gun
 * charge-via-ECS) must NOT be touched here. */
void player_tools_reset(void)
{
    if (!g_player_tools.initialized) {
        player_tools_init();
        return;
    }
    g_player_tools.emp_holding = false;
    g_player_tools.emp_hold_time = 0.0f;
    g_player_tools.emp_preview_radius = EMP_MIN_RADIUS;
}

void player_tools_handle_input(const input_t* in)
{
    if (!g_player_tools.initialized) player_tools_init();
    if (!in) return;

    if (input_pressed(in, ACT_SLOT_1)) {
        select_tool(PLAYER_TOOL_GRAV_GUN);
    } else if (input_pressed(in, ACT_SLOT_2)) {
        select_tool(PLAYER_TOOL_EMP);
    } else if (input_pressed(in, ACT_SLOT_3)) {
        select_tool(PLAYER_TOOL_NOISEMAKER);
    }
}

player_tool_id_t player_tools_selected(void)
{
    if (!g_player_tools.initialized) player_tools_init();
    return g_player_tools.selected;
}

bool player_tools_is_selected(player_tool_id_t tool)
{
    return player_tools_selected() == tool;
}

bool player_tools_get_view(player_tool_id_t tool, player_tool_view_t* out_view)
{
    if (!out_view) return false;
    if (tool < 0 || tool >= PLAYER_TOOL_COUNT) return false;

    *out_view = (player_tool_view_t){
        .id = tool,
        .label = tool_label(tool),
        .short_label = tool_short_label(tool),
        .detail = {0},
        .unlocked = tool_unlocked(tool),
        .meter_kind = PLAYER_TOOL_METER_NONE,
        .meter_value = 0.0f,
        .meter_max = 0.0f,
        .count = 0,
    };

    switch (tool) {
        case PLAYER_TOOL_GRAV_GUN:
            out_view->meter_kind = PLAYER_TOOL_METER_CHARGE;
            ecs_grav_gun_get_charge(&out_view->meter_value, &out_view->meter_max);
            return true;
        case PLAYER_TOOL_EMP:
            out_view->meter_kind = PLAYER_TOOL_METER_CHARGE;
            out_view->meter_value = g_player_tools.emp_charge;
            out_view->meter_max = g_player_tools.emp_max_charge;
            if (g_player_tools.emp_holding) {
                snprintf(out_view->detail, sizeof(out_view->detail), "%d px",
                         (int)(g_player_tools.emp_preview_radius + 0.5f));
            } else {
                snprintf(out_view->detail, sizeof(out_view->detail), "HOLD F");
            }
            return true;
        case PLAYER_TOOL_NOISEMAKER:
            out_view->meter_kind = PLAYER_TOOL_METER_COUNT;
            out_view->count = g_player_tools.noisemaker_count;
            snprintf(out_view->detail, sizeof(out_view->detail), "%ds  %dd",
                     NOISEMAKER_DELAY_CHOICES[g_player_tools.noisemaker_delay_idx],
                     NOISEMAKER_ROOM_HOPS_CHOICES[g_player_tools.noisemaker_room_hops_idx]);
            return true;
        case PLAYER_TOOL_COUNT:
            break;
    }

    return false;
}

int player_tools_noisemaker_delay_seconds(void)
{
    if (!g_player_tools.initialized) player_tools_init();
    return NOISEMAKER_DELAY_CHOICES[g_player_tools.noisemaker_delay_idx];
}

int player_tools_noisemaker_room_hops(void)
{
    if (!g_player_tools.initialized) player_tools_init();
    return NOISEMAKER_ROOM_HOPS_CHOICES[g_player_tools.noisemaker_room_hops_idx];
}

int player_tools_noisemaker_count(void)
{
    if (!g_player_tools.initialized) player_tools_init();
    return g_player_tools.noisemaker_count;
}

bool player_tools_noisemaker_has_any(void)
{
    return player_tools_noisemaker_count() > 0;
}

void player_tools_noisemaker_cycle_delay(void)
{
    if (!g_player_tools.initialized) player_tools_init();
    g_player_tools.noisemaker_delay_idx =
        (uint8_t)((g_player_tools.noisemaker_delay_idx + 1u)
                  % (sizeof(NOISEMAKER_DELAY_CHOICES) / sizeof(NOISEMAKER_DELAY_CHOICES[0])));
    ui_toast(0.8f, "Thumper delay: %ds", player_tools_noisemaker_delay_seconds());
}

void player_tools_noisemaker_cycle_room_hops(void)
{
    if (!g_player_tools.initialized) player_tools_init();
    g_player_tools.noisemaker_room_hops_idx =
        (uint8_t)((g_player_tools.noisemaker_room_hops_idx + 1u)
                  % (sizeof(NOISEMAKER_ROOM_HOPS_CHOICES) / sizeof(NOISEMAKER_ROOM_HOPS_CHOICES[0])));
    ui_toast(0.8f, "Thumper range: %d door%s",
             player_tools_noisemaker_room_hops(),
             player_tools_noisemaker_room_hops() == 1 ? "" : "s");
}

void player_tools_noisemaker_consume_one(void)
{
    if (!g_player_tools.initialized) player_tools_init();
    if (g_player_tools.noisemaker_count > 0) g_player_tools.noisemaker_count--;
}

void player_tools_noisemaker_add_one(void)
{
    if (!g_player_tools.initialized) player_tools_init();
    g_player_tools.noisemaker_count++;
}

void player_tools_noisemaker_gather_world(void)
{
    if (!g_player_tools.initialized) player_tools_init();
    for (int i = 0; i < ECS_MAX_ENTITIES; ++i) {
        if (!ecs_alive_idx(i)) continue;
        if ((ecs_mask[i] & CMP_MASK(CMP_NOISE_MAKER)) == 0) continue;
        g_player_tools.noisemaker_count++;
        ecs_destroy(handle_from_index(i));
    }
}

float player_tools_emp_charge_value(void)
{
    if (!g_player_tools.initialized) player_tools_init();
    return g_player_tools.emp_charge;
}

float player_tools_emp_charge_max(void)
{
    if (!g_player_tools.initialized) player_tools_init();
    return g_player_tools.emp_max_charge;
}

bool player_tools_emp_is_holding(void)
{
    if (!g_player_tools.initialized) player_tools_init();
    return g_player_tools.emp_holding;
}

void player_tools_emp_tick(float dt)
{
    if (!g_player_tools.initialized) player_tools_init();
    if (dt <= 0.0f) return;
    if (g_player_tools.emp_holding) return;

    g_player_tools.emp_charge += g_player_tools.emp_recharge_rate * dt;
    if (g_player_tools.emp_charge > g_player_tools.emp_max_charge) {
        g_player_tools.emp_charge = g_player_tools.emp_max_charge;
    }
}

bool player_tools_emp_can_begin_hold(void)
{
    if (!g_player_tools.initialized) player_tools_init();
    return g_player_tools.emp_charge >= g_player_tools.emp_max_charge;
}

void player_tools_emp_begin_hold(void)
{
    if (!g_player_tools.initialized) player_tools_init();
    if (!player_tools_emp_can_begin_hold()) return;
    g_player_tools.emp_holding = true;
    g_player_tools.emp_hold_time = 0.0f;
    g_player_tools.emp_preview_radius = EMP_MIN_RADIUS;
}

void player_tools_emp_cancel_hold(void)
{
    if (!g_player_tools.initialized) player_tools_init();
    g_player_tools.emp_holding = false;
    g_player_tools.emp_hold_time = 0.0f;
    g_player_tools.emp_preview_radius = EMP_MIN_RADIUS;
}

void player_tools_emp_update_hold(float dt)
{
    if (!g_player_tools.initialized) player_tools_init();
    if (!g_player_tools.emp_holding || dt <= 0.0f) return;

    g_player_tools.emp_hold_time += dt;
    if (g_player_tools.emp_hold_time > EMP_MAX_HOLD_SEC) {
        g_player_tools.emp_hold_time = EMP_MAX_HOLD_SEC;
    }

    {
        float t = g_player_tools.emp_hold_time / EMP_MAX_HOLD_SEC;
        if (t < 0.0f) t = 0.0f;
        if (t > 1.0f) t = 1.0f;
        g_player_tools.emp_preview_radius = EMP_MIN_RADIUS + ((EMP_MAX_RADIUS - EMP_MIN_RADIUS) * t);
    }
}

bool player_tools_emp_release(float* out_radius)
{
    if (!g_player_tools.initialized) player_tools_init();
    if (!g_player_tools.emp_holding) return false;

    bool fire = g_player_tools.emp_hold_time >= EMP_MIN_HOLD_SEC &&
                g_player_tools.emp_charge >= g_player_tools.emp_max_charge;
    float radius = g_player_tools.emp_preview_radius;
    player_tools_emp_cancel_hold();
    if (!fire) return false;

    g_player_tools.emp_charge = 0.0f;
    if (out_radius) *out_radius = radius;
    return true;
}

bool player_tools_emp_get_preview(player_tool_emp_preview_t* out_preview)
{
    if (!out_preview) return false;
    if (!g_player_tools.initialized) player_tools_init();

    *out_preview = (player_tool_emp_preview_t){
        .visible = g_player_tools.emp_holding,
        .radius = g_player_tools.emp_preview_radius,
        .hold_ratio = g_player_tools.emp_hold_time / EMP_MAX_HOLD_SEC,
    };
    if (out_preview->hold_ratio < 0.0f) out_preview->hold_ratio = 0.0f;
    if (out_preview->hold_ratio > 1.0f) out_preview->hold_ratio = 1.0f;
    return true;
}
