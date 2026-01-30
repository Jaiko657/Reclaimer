#pragma once

#include <stdbool.h>

typedef void (*dbgcmd_set_fn)(const char* args);
typedef void (*dbgcmd_get_fn)(const char* args);
typedef void (*dbgcmd_run_fn)(const char* args);

#if DEBUG_BUILD
void dbgcmd_register_set(const char* name, dbgcmd_set_fn fn);
void dbgcmd_register_get(const char* name, dbgcmd_get_fn fn);
void dbgcmd_register_run(const char* name, dbgcmd_run_fn fn);
void debug_command(const char* cmd);
#else
static inline void dbgcmd_register_set(const char* name, dbgcmd_set_fn fn) { (void)name; (void)fn; }
static inline void dbgcmd_register_get(const char* name, dbgcmd_get_fn fn) { (void)name; (void)fn; }
static inline void dbgcmd_register_run(const char* name, dbgcmd_run_fn fn) { (void)name; (void)fn; }
static inline void debug_command(const char* cmd)                           { (void)cmd; }
#endif
