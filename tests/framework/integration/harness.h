#pragma once

#include <stdbool.h>
#include <stddef.h>

typedef struct {
    char **lines;
    int count;
    int cap;
} TestScript;

typedef struct {
    int exit_code;
    bool ran_to_completion;
    bool timed_out;
    char *output;
    size_t output_len;
} HarnessResult;

typedef struct {
    const char *map_path;
    int max_seconds;
    bool head_mode;
    float time_scale;
} HarnessRunConfig;

void test_script_init(TestScript *s);
void test_script_free(TestScript *s);
bool test_script_add_cmd(TestScript *s, const char *cmd);
bool test_script_add_cmdf(TestScript *s, const char *fmt, ...);
bool test_script_add_wait_log(TestScript *s, const char *pattern, unsigned ticks);

bool harness_run_script(const TestScript *s, const HarnessRunConfig *cfg, HarnessResult *out);
void harness_result_free(HarnessResult *r);

bool harness_output_contains(const HarnessResult *r, const char *needle);
bool harness_output_regex(const HarnessResult *r, const char *pattern);

/* stubs: NULL or NULL-terminated array of feature names (e.g. {"map_gen", NULL}). */
bool harness_build_game(bool head_mode, const char *const *stubs);
bool harness_binary_path(bool head_mode, const char *const *stubs, char *out, size_t cap);

/* Selects which game binary subsequent harness_run_script() calls invoke.
 * Pass NULL to revert to the default for the current head mode. */
void harness_set_active_binary(const char *path);

/* Per-stub-set build cache. Build the binary at most once per unique stub set
 * across a run, then point harness_run_script at it. */
typedef struct {
    char keys[16][128];
    size_t count;
} HarnessBuildCache;

/* Build (if not already built and !no_build) the binary for this stub set, and
 * select it as the active binary for subsequent harness_run_script() calls.
 * Pass stubs=NULL or {NULL} for the no-stubs default binary. */
bool harness_ensure_built(HarnessBuildCache *cache, bool head_mode, bool no_build,
                          const char *const *stubs);

void harness_set_default_head_mode(bool head_mode);
bool harness_get_default_head_mode(void);
