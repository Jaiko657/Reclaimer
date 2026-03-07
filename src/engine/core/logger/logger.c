#include "engine/core/logger/logger.h"
#include <stdio.h>
#include <stdarg.h>
#include <ctype.h>
#include <string.h>

static log_sink_fn g_sink = NULL;
static log_level_t g_min  = LOG_LVL_TRACE;
#if DEBUG_BUILD
static log_debug_tap_fn g_debug_tap = NULL;
#endif

#define LOG_CAT_FILTER_MAX 64
#define LOG_CAT_NAME_MAX   32

static char g_allow_cats[LOG_CAT_FILTER_MAX][LOG_CAT_NAME_MAX];
static int g_allow_count = 0;
static char g_deny_cats[LOG_CAT_FILTER_MAX][LOG_CAT_NAME_MAX];
static int g_deny_count = 0;

static bool cat_name_equals_ci(const char* a, const char* b)
{
    if (!a || !b) return false;
    while (*a && *b) {
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) return false;
        ++a;
        ++b;
    }
    return *a == '\0' && *b == '\0';
}

static bool cat_name_equals_ci_span(const char* a, const char* b, size_t b_len)
{
    if (!a || !b) return false;
    for (size_t i = 0; i < b_len; ++i) {
        if (a[i] == '\0') return false;
        if (tolower((unsigned char)a[i]) != tolower((unsigned char)b[i])) return false;
    }
    return a[b_len] == '\0';
}

static void trim_span(const char** p_start, const char** p_end)
{
    const char* s = *p_start;
    const char* e = *p_end;
    while (s < e && isspace((unsigned char)*s)) ++s;
    while (e > s && isspace((unsigned char)e[-1])) --e;
    *p_start = s;
    *p_end = e;
}

static bool parse_csv_into(char dst[LOG_CAT_FILTER_MAX][LOG_CAT_NAME_MAX], int* out_count, const char* csv)
{
    if (!out_count || !csv) return false;

    int count = 0;
    const char* p = csv;
    while (*p != '\0') {
        const char* start = p;
        while (*p != '\0' && *p != ',') ++p;
        const char* end = p;
        trim_span(&start, &end);

        if (start < end) {
            size_t len = (size_t)(end - start);
            if (len >= LOG_CAT_NAME_MAX) return false;

            bool dup = false;
            for (int i = 0; i < count; ++i) {
                if (cat_name_equals_ci_span(dst[i], start, len)) {
                    dup = true;
                    break;
                }
            }
            if (!dup) {
                if (count >= LOG_CAT_FILTER_MAX) return false;
                memcpy(dst[count], start, len);
                dst[count][len] = '\0';
                ++count;
            }
        }

        if (*p == ',') ++p;
    }

    *out_count = count;
    return true;
}

static void list_to_csv(char src[LOG_CAT_FILTER_MAX][LOG_CAT_NAME_MAX], int count, char* out, size_t out_cap)
{
    if (!out || out_cap == 0) return;
    out[0] = '\0';
    if (count <= 0) return;

    size_t pos = 0;
    for (int i = 0; i < count; ++i) {
        const char* name = src[i];
        if (!name || name[0] == '\0') continue;
        if (i > 0) {
            if (pos + 1 >= out_cap) break;
            out[pos++] = ',';
        }
        for (size_t j = 0; name[j] != '\0'; ++j) {
            if (pos + 1 >= out_cap) break;
            out[pos++] = name[j];
        }
        if (pos + 1 >= out_cap) break;
    }
    out[pos] = '\0';
}

static bool cat_is_in_list(const char* name, char list[LOG_CAT_FILTER_MAX][LOG_CAT_NAME_MAX], int count)
{
    if (!name || name[0] == '\0') return false;
    for (int i = 0; i < count; ++i) {
        if (cat_name_equals_ci(name, list[i])) return true;
    }
    return false;
}

static bool category_is_allowed(const log_cat_t* cat)
{
    const char* name = (cat && cat->name) ? cat->name : NULL;
    if (cat_is_in_list(name, g_deny_cats, g_deny_count)) return false;
    if (g_allow_count > 0) return cat_is_in_list(name, g_allow_cats, g_allow_count);
    return true;
}

static void default_sink(log_level_t lvl, const log_cat_t* cat, const char* fmt, va_list ap){
    static const char* N[]={"TRACE","DEBUG","INFO","WARN","ERROR","FATAL"};
    fprintf(stderr, "[%s]%s%s%s", N[lvl],
            cat && cat->name ? "[" : "",
            cat && cat->name ? cat->name : "",
            cat && cat->name ? "] " : " ");
    vfprintf(stderr, fmt, ap);
    fputc('\n', stderr);
}

void log_set_sink(log_sink_fn sink){ g_sink = sink; }
void log_set_min_level(log_level_t lvl){ g_min = lvl; }
log_level_t log_get_min_level(void){ return g_min; }
bool log_would_log(log_level_t lvl){ return lvl >= g_min; }
#if DEBUG_BUILD
void log_set_debug_tap(log_debug_tap_fn tap){ g_debug_tap = tap; }
#endif

bool log_set_category_allow_csv(const char* csv)
{
    if (!csv) return false;
    char tmp[LOG_CAT_FILTER_MAX][LOG_CAT_NAME_MAX] = {{0}};
    int tmp_count = 0;
    if (!parse_csv_into(tmp, &tmp_count, csv)) return false;
    memcpy(g_allow_cats, tmp, sizeof(g_allow_cats));
    g_allow_count = tmp_count;
    return true;
}

bool log_set_category_deny_csv(const char* csv)
{
    if (!csv) return false;
    char tmp[LOG_CAT_FILTER_MAX][LOG_CAT_NAME_MAX] = {{0}};
    int tmp_count = 0;
    if (!parse_csv_into(tmp, &tmp_count, csv)) return false;
    memcpy(g_deny_cats, tmp, sizeof(g_deny_cats));
    g_deny_count = tmp_count;
    return true;
}

void log_clear_category_allow(void)
{
    memset(g_allow_cats, 0, sizeof(g_allow_cats));
    g_allow_count = 0;
}

void log_clear_category_deny(void)
{
    memset(g_deny_cats, 0, sizeof(g_deny_cats));
    g_deny_count = 0;
}

void log_clear_category_filters(void)
{
    log_clear_category_allow();
    log_clear_category_deny();
}

void log_get_category_allow_csv(char* out, size_t out_cap)
{
    list_to_csv(g_allow_cats, g_allow_count, out, out_cap);
}

void log_get_category_deny_csv(char* out, size_t out_cap)
{
    list_to_csv(g_deny_cats, g_deny_count, out, out_cap);
}

void log_msg(log_level_t lvl, const log_cat_t* cat, const char* fmt, ...){
    if (!log_would_log(lvl)) return;
    if (!category_is_allowed(cat)) return;
    va_list ap;
    va_start(ap, fmt);
#if DEBUG_BUILD
    va_list ap_copy;
    va_copy(ap_copy, ap);
#endif
    (g_sink ? g_sink : default_sink)(lvl, cat, fmt, ap);
#if DEBUG_BUILD
    if (g_debug_tap) {
        char msg[1024];
        vsnprintf(msg, sizeof(msg), fmt, ap_copy);
        g_debug_tap(lvl, cat, msg);
    }
    va_end(ap_copy);
#endif
    va_end(ap);
}
