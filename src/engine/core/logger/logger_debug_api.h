#pragma once

#include <stdbool.h>
#include <stddef.h>

#if DEBUG_BUILD
bool logger_debug_apply_log_level_arg(const char* value, char* err, size_t err_cap);
bool logger_debug_apply_log_cat_allow_arg(const char* value, char* err, size_t err_cap);
bool logger_debug_apply_log_cat_deny_arg(const char* value, char* err, size_t err_cap);
void logger_debug_clear_log_cat_filters_arg(void);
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
#endif
