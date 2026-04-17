#include "harness.h"
#include "junit_report.h"

#include <errno.h>
#include <fcntl.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define SUITE_DECL(name)                            \
    const char *name##_group_name(void);            \
    int run_##name##_suite(void)

SUITE_DECL(nav_tests);
SUITE_DECL(door_tests);
SUITE_DECL(drone_tests);
SUITE_DECL(thief_tests);
SUITE_DECL(spawn_prefab_tests);
SUITE_DECL(level_manager_tests);
SUITE_DECL(security_system_tests);
SUITE_DECL(mech_tests);
SUITE_DECL(grav_gun_tests);
SUITE_DECL(emp_tests);
SUITE_DECL(inventory_tests);

#define MAX_SUITE_STUBS 7

typedef const char *(*GroupNameFn)(void);
typedef int (*SuiteRunFn)(void);

typedef struct {
    GroupNameFn group_name;
    SuiteRunFn  run;
    /* NULL-terminated; empty means use the real implementation for everything. */
    const char *stubs[MAX_SUITE_STUBS + 1];
} IntegrationSuite;

#define SUITE(name, ...) \
    { name##_group_name, run_##name##_suite, { __VA_ARGS__ } }

static const IntegrationSuite g_suites[] = {
    SUITE(nav_tests),
    SUITE(door_tests),
    SUITE(drone_tests),
    SUITE(thief_tests),
    SUITE(spawn_prefab_tests),
    SUITE(level_manager_tests, "map_gen"), //use stubbed version otherwise might die to gas room etc
    SUITE(security_system_tests),
    SUITE(mech_tests),
    SUITE(grav_gun_tests),
    SUITE(emp_tests),
    SUITE(inventory_tests),
};

static const size_t g_suite_count = sizeof(g_suites) / sizeof(g_suites[0]);

static void usage(const char *argv0)
{
    fprintf(stderr,
            "Usage: %s [--head] [--no-build] [--junit] [--junit-dir path] [--group name]...\n",
            argv0);
}

static void print_group_banner(const char *group_name)
{
    printf("========== %s ==========\n", group_name ? group_name : "unknown_group");
    fflush(stdout);
}

static bool ensure_dir_p(const char *path)
{
    if (!path || path[0] == '\0') return false;

    char buf[1024];
    size_t n = strlen(path);
    if (n >= sizeof(buf)) return false;
    memcpy(buf, path, n + 1);

    for (size_t i = 1; i < n; ++i) {
        if (buf[i] != '/') continue;
        buf[i] = '\0';
        if (mkdir(buf, 0777) != 0 && errno != EEXIST) return false;
        buf[i] = '/';
    }

    if (mkdir(buf, 0777) != 0 && errno != EEXIST) return false;
    return true;
}

static bool read_entire_file(FILE *f, char **out_text, size_t *out_len)
{
    *out_text = NULL;
    *out_len = 0;
    if (fseek(f, 0, SEEK_END) != 0) return false;
    long sz = ftell(f);
    if (sz < 0) return false;
    if (fseek(f, 0, SEEK_SET) != 0) return false;

    char *buf = (char *)malloc((size_t)sz + 1);
    if (!buf) return false;
    size_t got = fread(buf, 1, (size_t)sz, f);
    buf[got] = '\0';
    *out_text = buf;
    *out_len = got;
    return true;
}

static int run_with_capture(SuiteRunFn run_fn, char **captured_text, size_t *captured_len)
{
    *captured_text = NULL;
    *captured_len = 0;

    FILE *capture = tmpfile();
    if (!capture) return run_fn();

    int saved_stdout = dup(STDOUT_FILENO);
    int saved_stderr = dup(STDERR_FILENO);
    if (saved_stdout < 0 || saved_stderr < 0) {
        if (saved_stdout >= 0) close(saved_stdout);
        if (saved_stderr >= 0) close(saved_stderr);
        fclose(capture);
        return run_fn();
    }

    int cap_fd = fileno(capture);
    fflush(stdout);
    fflush(stderr);
    if (dup2(cap_fd, STDOUT_FILENO) < 0 || dup2(cap_fd, STDERR_FILENO) < 0) {
        dup2(saved_stdout, STDOUT_FILENO);
        dup2(saved_stderr, STDERR_FILENO);
        close(saved_stdout);
        close(saved_stderr);
        fclose(capture);
        return run_fn();
    }

    int rc = run_fn();

    fflush(stdout);
    fflush(stderr);
    dup2(saved_stdout, STDOUT_FILENO);
    dup2(saved_stderr, STDERR_FILENO);
    close(saved_stdout);
    close(saved_stderr);

    if (!read_entire_file(capture, captured_text, captured_len)) {
        *captured_text = strdup("");
        *captured_len = 0;
    }
    fclose(capture);

    if (*captured_text && *captured_len > 0) {
        fwrite(*captured_text, 1, *captured_len, stdout);
        fflush(stdout);
    }

    return rc;
}

static const IntegrationSuite *suite_for_group_name(const char *group_name)
{
    if (!group_name || group_name[0] == '\0') return NULL;
    for (size_t i = 0; i < g_suite_count; ++i) {
        if (strcmp(g_suites[i].group_name(), group_name) == 0) return &g_suites[i];
    }
    return NULL;
}

static int run_suite(const IntegrationSuite *suite, bool junit, const char *junit_dir)
{
    if (!suite || !suite->run) return 1;
    const char *name = suite->group_name();
    print_group_banner(name);

    if (!junit) return suite->run();

    char *captured = NULL;
    size_t captured_len = 0;
    int rc = run_with_capture(suite->run, &captured, &captured_len);

    char xml_path[1024];
    snprintf(xml_path, sizeof(xml_path), "%s/%s.xml", junit_dir, name);

    char err_buf[256] = {0};
    bool ok = junit_report_write_from_unity_output(
        name, captured ? captured : "", rc, xml_path, err_buf, sizeof(err_buf));
    free(captured);

    if (!ok) {
        fprintf(stderr, "[integration] junit write failed for %s: %s\n",
                name, err_buf[0] ? err_buf : "unknown");
        return rc != 0 ? rc : 1;
    }
    return rc;
}

static int run_one(const IntegrationSuite *suite,
                   bool head_mode, bool no_build, bool junit, const char *junit_dir,
                   HarnessBuildCache *cache)
{
    if (!harness_ensure_built(cache, head_mode, no_build, suite->stubs)) return 1;
    return run_suite(suite, junit, junit_dir);
}

int main(int argc, char **argv)
{
    bool head_mode = false;
    bool no_build = false;
    bool junit = false;
    const char *junit_dir = "build/tests/junit/integration";
    const char *selected_groups[64] = {0};
    size_t selected_group_count = 0;

    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--head") == 0) {
            head_mode = true;
        } else if (strcmp(argv[i], "--no-build") == 0) {
            no_build = true;
        } else if (strcmp(argv[i], "--junit") == 0) {
            junit = true;
        } else if (strcmp(argv[i], "--junit-dir") == 0 && i + 1 < argc) {
            junit = true;
            junit_dir = argv[++i];
        } else if (strcmp(argv[i], "--group") == 0 && i + 1 < argc) {
            if (selected_group_count >= (sizeof(selected_groups) / sizeof(selected_groups[0]))) {
                fprintf(stderr, "[integration] too many --group arguments (max 64)\n");
                return 2;
            }
            selected_groups[selected_group_count++] = argv[++i];
        } else if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
            usage(argv[0]);
            return 0;
        } else {
            fprintf(stderr, "Unknown option: %s\n", argv[i]);
            usage(argv[0]);
            return 2;
        }
    }

    harness_set_default_head_mode(head_mode);

    if (junit && !ensure_dir_p(junit_dir)) {
        fprintf(stderr, "[integration] failed to create junit dir '%s': %s\n",
                junit_dir, strerror(errno));
        return 1;
    }

    HarnessBuildCache cache = {0};
    int final_rc = 0;

    if (selected_group_count > 0) {
        for (size_t i = 0; i < selected_group_count; ++i) {
            const IntegrationSuite *suite = suite_for_group_name(selected_groups[i]);
            if (!suite) {
                fprintf(stderr, "[integration] unknown group '%s'\n", selected_groups[i]);
                return 2;
            }
            int rc = run_one(suite, head_mode, no_build, junit, junit_dir, &cache);
            if (final_rc == 0 && rc != 0) final_rc = rc;
        }
        return final_rc;
    }

    for (size_t i = 0; i < g_suite_count; ++i) {
        int rc = run_one(&g_suites[i], head_mode, no_build, junit, junit_dir, &cache);
        if (final_rc == 0 && rc != 0) final_rc = rc;
    }
    return final_rc;
}
