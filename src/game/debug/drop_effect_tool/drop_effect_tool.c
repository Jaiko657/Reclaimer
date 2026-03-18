#include "game/debug/drop_effect_tool/drop_effect_tool.h"

#if DEBUG_BUILD

#include "engine/debug/debug_commands/debug_command_registry.h"
#include "engine/ecs/core/ecs_core.h"
#include "engine/ecs/ecs_engine.h"
#include "engine/services/effects/fx_anim_library.h"
#include "engine/services/toast/toast.h"
#include "game/debug/debug_handle_ref.h"
#include "game/game_fx_ids.h"

#include <math.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>

static bool s_enabled = false;
static char s_preset_id[64] = GAME_FX_DROP_DUST;

static void normalize_preset_cli_name(const char* in, char* out, size_t out_sz)
{
    if (!in || !out || out_sz == 0) return;
    if (strcasecmp(in, "dust") == 0 || strcasecmp(in, "DROP_DUST") == 0) {
        snprintf(out, out_sz, "%s", GAME_FX_DROP_DUST);
        return;
    }
    snprintf(out, out_sz, "%s", in);
}

void drop_effect_tool_set_enabled(bool v)
{
    s_enabled = v;
}

bool drop_effect_tool_get_enabled(void)
{
    return s_enabled;
}

static int find_clicked_entity(float world_x, float world_y)
{
    int best = -1;
    float best_d2 = 0.0f;

    for (int i = 0; i < ECS_MAX_ENTITIES; ++i) {
        if (!ecs_alive_idx(i)) continue;
        ComponentMask mask = ecs_mask[i];
        if ((mask & CMP_MASK(CMP_POS)) == 0) continue;

        float cx = cmp_pos[i].x;
        float cy = cmp_pos[i].y;
        float hx = 8.0f;
        float hy = 8.0f;

        if (mask & CMP_MASK(CMP_COL)) {
            if (cmp_col[i].hx > 0.0f) hx = cmp_col[i].hx;
            if (cmp_col[i].hy > 0.0f) hy = cmp_col[i].hy;
        } else if (mask & CMP_MASK(CMP_SPR)) {
            float w = fabsf(cmp_spr[i].src.w);
            float h = fabsf(cmp_spr[i].src.h);
            if (w > 0.0f) hx = w * 0.5f;
            if (h > 0.0f) hy = h * 0.5f;
        }

        if (world_x < cx - hx || world_x > cx + hx ||
            world_y < cy - hy || world_y > cy + hy) {
            continue;
        }

        float dx = world_x - cx;
        float dy = world_y - cy;
        float d2 = dx * dx + dy * dy;
        if (best < 0 || d2 < best_d2) {
            best = i;
            best_d2 = d2;
        }
    }

    return best;
}

void drop_effect_tool_on_click(float world_x, float world_y)
{
    int idx = find_clicked_entity(world_x, world_y);
    if (idx < 0) {
        ui_toast(1.0f, "Effect spawn tool: no entity");
        return;
    }

    gfx_vec2 pos = { .x = cmp_pos[idx].x, .y = cmp_pos[idx].y };
    (void)ecs_get_feet_position(handle_from_index(idx), &pos);
    if (!fx_anim_library_spawn(s_preset_id, pos)) {
        ui_toast(1.0f, "Effect spawn tool: spawn failed");
        return;
    }

    char ref[96];
    debug_handle_ref_format(handle_from_index(idx), ref, sizeof(ref));
    dbgcmd_replyf("effect_spawn_tool: spawned %s at %.1f,%.1f on %s\n",
                  s_preset_id, pos.x, pos.y, ref);
}

static void handle_set_drop_effect_tool(const char* args)
{
    int v = 0;
    if (sscanf(args, "%d", &v) != 1 || (v != 0 && v != 1)) {
        dbgcmd_replyf("usage: set effect_spawn_tool <0|1>\n");
        return;
    }

    drop_effect_tool_set_enabled(v != 0);
    dbgcmd_replyf("effect_spawn_tool: %s\n",
                  drop_effect_tool_get_enabled() ? "on" : "off");
    ui_toast(1.0f, "Effect spawn tool: %s",
             drop_effect_tool_get_enabled() ? "on" : "off");
}

static void handle_get_drop_effect_tool(const char* args)
{
    (void)args;
    dbgcmd_replyf("effect_spawn_tool: %s\n",
                  drop_effect_tool_get_enabled() ? "true" : "false");
}

static void handle_run_drop_effect_tool_toggle(const char* args)
{
    (void)args;
    drop_effect_tool_set_enabled(!drop_effect_tool_get_enabled());
    dbgcmd_replyf("effect_spawn_tool: %s\n",
                  drop_effect_tool_get_enabled() ? "on" : "off");
    ui_toast(1.0f, "Effect spawn tool: %s",
             drop_effect_tool_get_enabled() ? "on" : "off");
}

static void handle_set_effect_spawn_preset(const char* args)
{
    char name[64] = {0};
    if (sscanf(args, "%63s", name) != 1) {
        dbgcmd_replyf("usage: set effect_spawn_preset <name>\n");
        return;
    }
    char resolved[64];
    normalize_preset_cli_name(name, resolved, sizeof(resolved));
    if (!fx_anim_library_has(resolved)) {
        dbgcmd_replyf("effect_spawn_preset: unknown '%s' (try %s)\n", name, GAME_FX_DROP_DUST);
        return;
    }
    snprintf(s_preset_id, sizeof(s_preset_id), "%s", resolved);
    dbgcmd_replyf("effect_spawn_preset: %s\n", s_preset_id);
}

static void handle_get_effect_spawn_preset(const char* args)
{
    (void)args;
    dbgcmd_replyf("effect_spawn_preset: %s\n", s_preset_id);
}

static void handle_run_effect_spawn(const char* args)
{
    char name[64] = {0};
    float x = 0.0f;
    float y = 0.0f;
    if (sscanf(args, "%63s %f %f", name, &x, &y) != 3) {
        dbgcmd_replyf("usage: run effect_spawn <preset> <x> <y>\n");
        return;
    }
    char resolved[64];
    normalize_preset_cli_name(name, resolved, sizeof(resolved));
    if (!fx_anim_library_has(resolved)) {
        dbgcmd_replyf("effect_spawn: unknown preset '%s'\n", name);
        return;
    }
    bool ok = fx_anim_library_spawn(resolved, (gfx_vec2){ .x = x, .y = y });
    dbgcmd_replyf("effect_spawn: %s %s at %.1f,%.1f\n",
                  ok ? "spawned" : "failed", resolved, x, y);
}

void debug_command_register_drop_effect_tool(void)
{
    dbgcmd_register_set("effect_spawn_tool", handle_set_drop_effect_tool);
    dbgcmd_register_get("effect_spawn_tool", handle_get_drop_effect_tool);
    dbgcmd_register_run("effect_spawn_tool_toggle", handle_run_drop_effect_tool_toggle);
    dbgcmd_register_set("effect_spawn_preset", handle_set_effect_spawn_preset);
    dbgcmd_register_get("effect_spawn_preset", handle_get_effect_spawn_preset);
    dbgcmd_register_run("effect_spawn", handle_run_effect_spawn);

    // Backward-compatible aliases.
    dbgcmd_register_set("drop_effect_tool", handle_set_drop_effect_tool);
    dbgcmd_register_get("drop_effect_tool", handle_get_drop_effect_tool);
    dbgcmd_register_run("drop_effect_tool_toggle", handle_run_drop_effect_tool_toggle);
}

#endif
