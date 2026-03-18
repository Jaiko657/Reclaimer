#include "engine/debug/debug_commands/debug_command_registry.h"
#include "game/debug/debug_handle_ref.h"
#include "game/debug/overlays/game_debug_facts_overlay.h"
#include "game/ecs/ecs_game.h"

#include "engine/ecs/core/ecs_core.h"

#include <stdio.h>
#include <string.h>

#if DEBUG_BUILD

static void handle_set_show_facts_overlay(const char* args)
{
    int v = 0;
    if (sscanf(args, "%d", &v) != 1) {
        dbgcmd_replyf("usage: set show_facts_overlay <0|1>\n");
        return;
    }
    game_debug_facts_overlay_set(v != 0);
    dbgcmd_replyf("show_facts_overlay: %s\n", v != 0 ? "on" : "off");
}

static void handle_get_show_facts_overlay(const char* args)
{
    (void)args;
    dbgcmd_replyf("show_facts_overlay: %s\n",
                  game_debug_facts_overlay_get() ? "true" : "false");
}

static void handle_set_facts_overlay_target(const char* args)
{
    const char* p = skip_ws(args);
    if (!p || *p == '\0' || strcmp(p, "auto") == 0 || strcmp(p, "none") == 0) {
        game_debug_facts_overlay_clear_target();
        dbgcmd_replyf("facts_overlay_target: auto\n");
        return;
    }

    ecs_entity_t e = ecs_null();
    if (!get_handle(&p, &e)) {
        dbgcmd_replyf("usage: set facts_overlay_target <entity_name|idx gen|auto>\n");
        return;
    }

    if (!game_debug_facts_overlay_set_target(e)) {
        dbgcmd_replyf("facts_overlay_target: entity has no AI_FACTS component\n");
        return;
    }

    char ref[128] = {0};
    debug_handle_ref_format(e, ref, sizeof(ref));
    dbgcmd_replyf("facts_overlay_target: %s\n", ref);
}

static void handle_get_facts_overlay_target(const char* args)
{
    (void)args;
    if (!game_debug_facts_overlay_has_explicit_target()) {
        dbgcmd_replyf("facts_overlay_target: auto\n");
        return;
    }

    ecs_entity_t e = game_debug_facts_overlay_get_target();
    char ref[128] = {0};
    debug_handle_ref_format(e, ref, sizeof(ref));
    dbgcmd_replyf("facts_overlay_target: %s\n", ref);
}

void debug_command_register_facts_overlay(void)
{
    dbgcmd_register_set("show_facts_overlay", handle_set_show_facts_overlay);
    dbgcmd_register_get("show_facts_overlay", handle_get_show_facts_overlay);
    dbgcmd_register_set("facts_overlay_target", handle_set_facts_overlay_target);
    dbgcmd_register_get("facts_overlay_target", handle_get_facts_overlay_target);
}

#endif // DEBUG_BUILD
