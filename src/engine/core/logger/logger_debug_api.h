#pragma once

#include <stdbool.h>
#include <stddef.h>

#if DEBUG_BUILD
bool logger_debug_apply_log_level_arg(const char* value, char* err, size_t err_cap);
bool logger_debug_apply_log_cat_allow_arg(const char* value, char* err, size_t err_cap);
bool logger_debug_apply_log_cat_deny_arg(const char* value, char* err, size_t err_cap);
void logger_debug_clear_log_cat_filters_arg(void);
void logger_debug_recent_clear(void);
bool logger_debug_recent_contains(const char* pattern);
/* Searches for pattern starting at *inout_pos. On match, advances *inout_pos to
   just past the matched text so the next call won't re-match the same occurrence. */
bool logger_debug_recent_contains_after(const char* pattern, size_t* inout_pos);
#else
static inline bool logger_debug_apply_log_level_arg(const char* value, char* err, size_t err_cap)
{
    (void)value;
    (void)err;
    (void)err_cap;
    return false;
}

static inline bool logger_debug_apply_log_cat_allow_arg(const char* value, char* err, size_t err_cap)
{
    (void)value;
    (void)err;
    (void)err_cap;
    return false;
}

static inline bool logger_debug_apply_log_cat_deny_arg(const char* value, char* err, size_t err_cap)
{
    (void)value;
    (void)err;
    (void)err_cap;
    return false;
}

static inline void logger_debug_clear_log_cat_filters_arg(void)
{
}

static inline void logger_debug_recent_clear(void)
{
}

static inline bool logger_debug_recent_contains(const char* pattern)
{
    (void)pattern;
    return false;
}

static inline bool logger_debug_recent_contains_after(const char* pattern, size_t* inout_pos)
{
    (void)pattern;
    (void)inout_pos;
    return false;
}
#endif
