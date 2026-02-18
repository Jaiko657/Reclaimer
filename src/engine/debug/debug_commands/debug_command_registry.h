#pragma once

#include <stdbool.h>
#include "engine/ecs/ecs.h"

typedef void (*dbgcmd_set_fn)(const char* args);
typedef void (*dbgcmd_get_fn)(const char* args);
typedef void (*dbgcmd_run_fn)(const char* args);

#if DEBUG_BUILD
void dbgcmd_register_set(const char* name, dbgcmd_set_fn fn);
void dbgcmd_register_get(const char* name, dbgcmd_get_fn fn);
void dbgcmd_register_run(const char* name, dbgcmd_run_fn fn);
void debug_command(const char* cmd);
void dbgcmd_replyf(const char* fmt, ...);
const char* skip_ws(const char* s);
bool get_handle(const char** args, ecs_entity_t* out_handle); //Uses name_entity_map for name lookup.
#else
static inline void dbgcmd_register_set(const char* name, dbgcmd_set_fn fn) { (void)name; (void)fn; }
static inline void dbgcmd_register_get(const char* name, dbgcmd_get_fn fn) { (void)name; (void)fn; }
static inline void dbgcmd_register_run(const char* name, dbgcmd_run_fn fn) { (void)name; (void)fn; }
static inline void debug_command(const char* cmd)                           { (void)cmd; }
static inline void dbgcmd_replyf(const char* fmt, ...)                      { (void)fmt; }
static inline const char* skip_ws(const char* s)                            { return s; }
static inline bool get_handle(const char** args, ecs_entity_t* out_handle)  { (void)args; (void)out_handle; return false; }
#endif
