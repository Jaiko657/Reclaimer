#pragma once

#include <stdbool.h>
#include <stdint.h>

#if DEBUG_BUILD
typedef enum {
    PROC_GEN_LOG_PIPELINE    = 1u << 0,  /* phase transitions in pipeline.c, regenerate, retries */
    PROC_GEN_LOG_GENERATION  = 1u << 1,  /* phase 01 (generator/rooms/graph/corridors/seed_fix) */
    PROC_GEN_LOG_STRUCTURAL  = 1u << 2,  /* phase 02 (gaps, door widen, room expand) */
    PROC_GEN_LOG_AREAS       = 1u << 3,  /* phase 03 */
    PROC_GEN_LOG_TILED       = 1u << 4,  /* phase 04 */
    PROC_GEN_LOG_ENTITIES    = 1u << 5,  /* phase 05 */
    PROC_GEN_LOG_EXPORT      = 1u << 6,  /* phase 06 (tmx/portal/entrance) */
    PROC_GEN_LOG_DECORATIONS = 1u << 7,  /* phase 08 */
    PROC_GEN_LOG_VALIDATION  = 1u << 8,  /* post-placement / post-structural validators */
    PROC_GEN_LOG_ALL         = (1u << 9) - 1u,
} proc_gen_log_flags_t;

void proc_gen_log_set_mask(uint32_t mask);
uint32_t proc_gen_log_get_mask(void);
bool proc_gen_log_get_category(proc_gen_log_flags_t category);
void proc_gen_log_set_category(proc_gen_log_flags_t category, bool enabled);
void proc_gen_logf(proc_gen_log_flags_t category, const char* fmt, ...);

#define PROC_GEN_LOG(category, fmt, ...) \
    proc_gen_logf((category), (fmt), ##__VA_ARGS__)
#else
typedef enum {
    PROC_GEN_LOG_PIPELINE    = 1u << 0,
    PROC_GEN_LOG_GENERATION  = 1u << 1,
    PROC_GEN_LOG_STRUCTURAL  = 1u << 2,
    PROC_GEN_LOG_AREAS       = 1u << 3,
    PROC_GEN_LOG_TILED       = 1u << 4,
    PROC_GEN_LOG_ENTITIES    = 1u << 5,
    PROC_GEN_LOG_EXPORT      = 1u << 6,
    PROC_GEN_LOG_DECORATIONS = 1u << 7,
    PROC_GEN_LOG_VALIDATION  = 1u << 8,
    PROC_GEN_LOG_ALL         = (1u << 9) - 1u,
} proc_gen_log_flags_t;

static inline void proc_gen_log_set_mask(uint32_t mask) { (void)mask; }
static inline uint32_t proc_gen_log_get_mask(void) { return 0u; }
static inline bool proc_gen_log_get_category(proc_gen_log_flags_t category)
{
    (void)category;
    return false;
}
static inline void proc_gen_log_set_category(proc_gen_log_flags_t category, bool enabled)
{
    (void)category;
    (void)enabled;
}
static inline void proc_gen_logf(proc_gen_log_flags_t category, const char* fmt, ...)
{
    (void)category;
    (void)fmt;
}

#define PROC_GEN_LOG(category, fmt, ...) \
    do { (void)(category); } while (0)
#endif
