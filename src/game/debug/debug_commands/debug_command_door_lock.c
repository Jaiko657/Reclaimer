#include "engine/debug/debug_commands/debug_command_registry.h"
#include "game/ecs/ecs_game.h"
#include "game/services/doors/door_registry.h"
#include "engine/ecs/core/ecs_core.h"

#include <stdio.h>
#include <string.h>
#include <strings.h>

#if DEBUG_BUILD

static bool parse_bool_loose(const char* s, bool* out)
{
    if (!s || !out) return false;
    if (strcasecmp(s, "1") == 0 || strcasecmp(s, "true") == 0 || strcasecmp(s, "yes") == 0 || strcasecmp(s, "on") == 0) {
        *out = true;
        return true;
    }
    if (strcasecmp(s, "0") == 0 || strcasecmp(s, "false") == 0 || strcasecmp(s, "no") == 0 || strcasecmp(s, "off") == 0) {
        *out = false;
        return true;
    }
    return false;
}

static bool resolve_door_index(const char* args, int* out_idx)
{
    if (!out_idx) return false;
    const char* p = skip_ws(args);
    ecs_entity_t e = ecs_null();
    if (!get_handle(&p, &e)) return false;
    int idx = ent_index_checked(e);
    if (idx < 0) return false;
    if ((ecs_mask[idx] & CMP_MASK(CMP_DOOR)) == 0) return false;
    *out_idx = idx;
    return true;
}

static void print_door_lock_status(int idx)
{
    const char* name = (ecs_mask[idx] & CMP_MASK(CMP_NAME)) ? cmp_name[idx].name : "(unnamed)";
    dbgcmd_replyf("door_lock: %s (%u:%u) locked=%d\n",
           name ? name : "(unnamed)",
           handle_from_index(idx).idx, handle_from_index(idx).gen,
           cmp_door[idx].locked ? 1 : 0);
}

static void handle_run_door_lock(const char* args)
{
    int idx = -1;
    if (!resolve_door_index(args, &idx)) {
        dbgcmd_replyf("usage: set door_lock <door_name|idx gen> <0|1>\n");
        return;
    }

    const char* p = skip_ws(args);
    ecs_entity_t ignore = ecs_null();
    if (!get_handle(&p, &ignore)) {
        dbgcmd_replyf("usage: set door_lock <door_name|idx gen> <0|1>\n");
        return;
    }

    const char* tail = skip_ws(p);
    bool value = false;
    if (!tail || !*tail) {
        dbgcmd_replyf("usage: set door_lock <door_name|idx gen> <0|1>\n");
        return;
    }
    if (!parse_bool_loose(tail, &value)) {
        dbgcmd_replyf("door_lock: invalid value '%s' (expected 0/1,true/false)\n", tail);
        return;
    }

    cmp_door[idx].locked = value;
    door_registry_update_entity(handle_from_index(idx));
    print_door_lock_status(idx);
}

static void handle_run_door_lock_toggle(const char* args)
{
    int idx = -1;
    if (!resolve_door_index(args, &idx)) {
        dbgcmd_replyf("usage: run door_lock_toggle <door_name|idx gen>\n");
        return;
    }
    cmp_door[idx].locked = !cmp_door[idx].locked;
    door_registry_update_entity(handle_from_index(idx));
    print_door_lock_status(idx);
}

static void handle_get_door_lock(const char* args)
{
    int idx = -1;
    if (!resolve_door_index(args, &idx)) {
        dbgcmd_replyf("usage: get door_lock <door_name|idx gen>\n");
        return;
    }
    print_door_lock_status(idx);
}

static void handle_set_door_registry_log(const char* args)
{
    bool value = false;
    const char* p = skip_ws(args);
    if (!p || !*p || !parse_bool_loose(p, &value)) {
        dbgcmd_replyf("usage: set door_registry_log <0|1>\n");
        return;
    }
    door_registry_debug_set_logging(value);
    dbgcmd_replyf("door_registry_log: %s\n", value ? "on" : "off");
}

static void handle_get_door_registry_log(const char* args)
{
    (void)args;
    dbgcmd_replyf("door_registry_log: %s\n", door_registry_debug_get_logging() ? "true" : "false");
}

void debug_command_register_door_lock(void)
{
    dbgcmd_register_set("door_lock", handle_run_door_lock);
    dbgcmd_register_run("door_lock_toggle", handle_run_door_lock_toggle);
    dbgcmd_register_get("door_lock", handle_get_door_lock);
    dbgcmd_register_set("door_registry_log", handle_set_door_registry_log);
    dbgcmd_register_get("door_registry_log", handle_get_door_registry_log);
}

#endif
