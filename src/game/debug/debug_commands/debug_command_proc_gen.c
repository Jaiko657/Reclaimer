#include "engine/debug/debug_commands/debug_command_registry.h"
#include "game/services/procedural_generation/proc_gen_debug.h"

#include <stdio.h>
#include <string.h>
#include <strings.h>

#if DEBUG_BUILD

static bool proc_gen_log_mask_from_token(const char* token, uint32_t* out_mask)
{
    if (!token || !out_mask) return false;
    if (strcasecmp(token, "pipeline") == 0)    { *out_mask = PROC_GEN_LOG_PIPELINE;    return true; }
    if (strcasecmp(token, "generation") == 0)  { *out_mask = PROC_GEN_LOG_GENERATION;  return true; }
    if (strcasecmp(token, "structural") == 0)  { *out_mask = PROC_GEN_LOG_STRUCTURAL;  return true; }
    if (strcasecmp(token, "areas") == 0)       { *out_mask = PROC_GEN_LOG_AREAS;       return true; }
    if (strcasecmp(token, "tiled") == 0)       { *out_mask = PROC_GEN_LOG_TILED;       return true; }
    if (strcasecmp(token, "entities") == 0)    { *out_mask = PROC_GEN_LOG_ENTITIES;    return true; }
    if (strcasecmp(token, "export") == 0)      { *out_mask = PROC_GEN_LOG_EXPORT;      return true; }
    if (strcasecmp(token, "decorations") == 0) { *out_mask = PROC_GEN_LOG_DECORATIONS; return true; }
    if (strcasecmp(token, "validation") == 0)  { *out_mask = PROC_GEN_LOG_VALIDATION;  return true; }
    return false;
}

static bool parse_proc_gen_log_csv(const char* csv, uint32_t* out_mask)
{
    if (!csv || !out_mask) return false;
    if (strcasecmp(csv, "all") == 0) {
        *out_mask = PROC_GEN_LOG_ALL;
        return true;
    }
    if (strcasecmp(csv, "none") == 0 || strcasecmp(csv, "off") == 0) {
        *out_mask = 0u;
        return true;
    }

    char buf[128] = {0};
    strncpy(buf, csv, sizeof(buf) - 1);

    uint32_t mask = 0u;
    char* tok = strtok(buf, ",");
    while (tok) {
        uint32_t bit = 0u;
        if (!proc_gen_log_mask_from_token(tok, &bit)) {
            return false;
        }
        mask |= bit;
        tok = strtok(NULL, ",");
    }
    *out_mask = mask;
    return true;
}

static void print_proc_gen_log_mask(uint32_t mask)
{
    dbgcmd_replyf(
        "proc_gen_log: mask=%u [pipeline=%d generation=%d structural=%d areas=%d tiled=%d entities=%d export=%d decorations=%d validation=%d]\n",
        mask,
        (mask & PROC_GEN_LOG_PIPELINE)    ? 1 : 0,
        (mask & PROC_GEN_LOG_GENERATION)  ? 1 : 0,
        (mask & PROC_GEN_LOG_STRUCTURAL)  ? 1 : 0,
        (mask & PROC_GEN_LOG_AREAS)       ? 1 : 0,
        (mask & PROC_GEN_LOG_TILED)       ? 1 : 0,
        (mask & PROC_GEN_LOG_ENTITIES)    ? 1 : 0,
        (mask & PROC_GEN_LOG_EXPORT)      ? 1 : 0,
        (mask & PROC_GEN_LOG_DECORATIONS) ? 1 : 0,
        (mask & PROC_GEN_LOG_VALIDATION)  ? 1 : 0);
}

static void handle_set_proc_gen_log(const char* args)
{
    char csv[128] = {0};
    int value = -1;
    if (sscanf(args, "%127s %d", csv, &value) != 2 || (value != 0 && value != 1)) {
        dbgcmd_replyf(
            "usage: set proc_gen_log <all|none|pipeline,generation,structural,areas,tiled,entities,export,decorations,validation> <0|1>\n");
        return;
    }

    uint32_t target_mask = 0u;
    if (!parse_proc_gen_log_csv(csv, &target_mask)) {
        dbgcmd_replyf("proc_gen_log: invalid category csv '%s'\n", csv);
        return;
    }

    uint32_t current_mask = proc_gen_log_get_mask();
    if (strcasecmp(csv, "none") == 0 || strcasecmp(csv, "off") == 0) {
        current_mask = 0u;
    } else if (strcasecmp(csv, "all") == 0) {
        current_mask = (value != 0) ? PROC_GEN_LOG_ALL : 0u;
    } else if (value != 0) {
        current_mask |= target_mask;
    } else {
        current_mask &= ~target_mask;
    }

    proc_gen_log_set_mask(current_mask);
    print_proc_gen_log_mask(proc_gen_log_get_mask());
}

static void handle_get_proc_gen_log(const char* args)
{
    (void)args;
    print_proc_gen_log_mask(proc_gen_log_get_mask());
}

void debug_command_register_proc_gen(void)
{
    dbgcmd_register_set("proc_gen_log", handle_set_proc_gen_log);
    dbgcmd_register_get("proc_gen_log", handle_get_proc_gen_log);
}

#endif
