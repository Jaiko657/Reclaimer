#pragma once
#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>

// Use names that won't collide with raylib.h
typedef enum {
    LOG_LVL_TRACE = 0,
    LOG_LVL_DEBUG,
    LOG_LVL_INFO,
    LOG_LVL_WARN,
    LOG_LVL_ERROR,
    LOG_LVL_FATAL
} log_level_t;

typedef struct {
    const char* name;   // optional category name, e.g. "ECS","ASSET"
} log_cat_t;

typedef void (*log_sink_fn)(log_level_t lvl, const log_cat_t* cat, const char* fmt, va_list ap);
#if DEBUG_BUILD
typedef void (*log_debug_tap_fn)(log_level_t lvl, const log_cat_t* cat, const char* msg);
#endif

// Core API
void log_set_sink(log_sink_fn sink);
void log_set_min_level(log_level_t lvl);
log_level_t log_get_min_level(void);
bool log_would_log(log_level_t lvl);
void log_msg(log_level_t lvl, const log_cat_t* cat, const char* fmt, ...);

/* Category filters (case-insensitive exact match).
   - deny list always blocks matching categories.
   - if allow list is non-empty, only allowed categories pass (subject to deny).
   - uncategorized logs (no cat name) are blocked when allow list is non-empty. */
bool log_set_category_allow_csv(const char* csv);
bool log_set_category_deny_csv(const char* csv);
void log_clear_category_allow(void);
void log_clear_category_deny(void);
void log_clear_category_filters(void);
void log_get_category_allow_csv(char* out, size_t out_cap);
void log_get_category_deny_csv(char* out, size_t out_cap);

#if DEBUG_BUILD
void log_set_debug_tap(log_debug_tap_fn tap);
#else
static inline void log_set_debug_tap(void* tap) { (void)tap; }
#endif

// Convenience
#define LOGC(cat, lvl, fmt, ...) do { if (log_would_log(lvl)) { log_cat_t _cat_tmp_ = (cat); log_msg((lvl), &_cat_tmp_, fmt, ##__VA_ARGS__); } } while (0)
#define LOG(lvl, fmt, ...)       do{ static const log_cat_t _anon = { .name = NULL }; if(log_would_log(lvl)) log_msg((lvl), &_anon, fmt, ##__VA_ARGS__); }while(0)

// Common categories
#define LOGCAT(name) ((log_cat_t){ #name })
#define LOGCAT_ECS   ((log_cat_t){ "ECS" })
#define LOGCAT_REND  ((log_cat_t){ "RENDER" })
#define LOGCAT_ASSET ((log_cat_t){ "ASSET" })
#define LOGCAT_MAIN  ((log_cat_t){ "MAIN" })
#define LOGCAT_TILE  ((log_cat_t){ "TILE" })
#define LOGCAT_PREFAB ((log_cat_t){ "PREFAB" })
#define LOGCAT_WORLD ((log_cat_t){ "WORLD" })
#define LOGCAT_DEBUG ((log_cat_t){ "DEBUG" })
#define LOGCAT_DEBUG_CMD ((log_cat_t){ "DEBUG_CMD" })
#define LOGCAT_AI ((log_cat_t){ "AI" })
#define LOGCAT_NAV ((log_cat_t){ "NAV" })
#define LOGCAT_DOOR ((log_cat_t){ "DOOR" })
#define LOGCAT_PERCEPTION ((log_cat_t){ "PERCEPTION" })
#define LOGCAT_BACKEND ((log_cat_t){ "BACKEND" })


#if DEBUG_BUILD
void debug_command_register_logger(void);
#else
static inline void debug_command_register_logger(void) {}
#endif
