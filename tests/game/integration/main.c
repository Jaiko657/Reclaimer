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

const char *nav_tests_group_name(void);
int run_nav_tests_suite(void);
const char *door_tests_group_name(void);
int run_door_tests_suite(void);
const char *drone_tests_group_name(void);
int run_drone_tests_suite(void);
const char *thief_tests_group_name(void);
int run_thief_tests_suite(void);
const char *spawn_prefab_tests_group_name(void);
int run_spawn_prefab_tests_suite(void);
const char *level_manager_tests_group_name(void);
int run_level_manager_tests_suite(void);
const char *security_system_tests_group_name(void);
int run_security_system_tests_suite(void);
const char *mech_tests_group_name(void);
int run_mech_tests_suite(void);

typedef struct {
    const char *group_name;
    int (*run_fn)(void);
} IntegrationSuite;

static IntegrationSuite g_suites[] = {
    {NULL, NULL},
    {NULL, NULL},
    {NULL, NULL},
    {NULL, NULL},
    {NULL, NULL},
    {NULL, NULL},
    {NULL, NULL},
    {NULL, NULL},
};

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

static int run_with_capture(int (*run_fn)(void), char **captured_text, size_t *captured_len)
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

static IntegrationSuite *suite_for_group_name(const char *group_name)
{
    if (!group_name || group_name[0] == '\0') return NULL;
    for (size_t i = 0; i < sizeof(g_suites) / sizeof(g_suites[0]); ++i) {
        if (!g_suites[i].group_name) continue;
        if (strcmp(g_suites[i].group_name, group_name) == 0) return &g_suites[i];
    }
    return NULL;
}

static int run_suite(const IntegrationSuite *suite, bool junit, const char *junit_dir)
{
    if (!suite || !suite->run_fn) return 1;
    print_group_banner(suite->group_name);

    if (!junit) return suite->run_fn();

    char *captured = NULL;
    size_t captured_len = 0;
    int rc = run_with_capture(suite->run_fn, &captured, &captured_len);

    char xml_path[1024];
    snprintf(xml_path, sizeof(xml_path), "%s/%s.xml", junit_dir, suite->group_name);

    char err_buf[256] = {0};
    bool ok = junit_report_write_from_unity_output(
        suite->group_name,
        captured ? captured : "",
        rc,
        xml_path,
        err_buf,
        sizeof(err_buf)
    );
    free(captured);

    if (!ok) {
        fprintf(stderr,
                "[integration] junit write failed for %s: %s\n",
                suite->group_name,
                err_buf[0] ? err_buf : "unknown");
        return rc != 0 ? rc : 1;
    }

    return rc;
}

int main(int argc, char **argv)
{
    g_suites[0].group_name = nav_tests_group_name();
    g_suites[0].run_fn = run_nav_tests_suite;
    g_suites[1].group_name = door_tests_group_name();
    g_suites[1].run_fn = run_door_tests_suite;
    g_suites[2].group_name = drone_tests_group_name();
    g_suites[2].run_fn = run_drone_tests_suite;
    g_suites[3].group_name = thief_tests_group_name();
    g_suites[3].run_fn = run_thief_tests_suite;
    g_suites[4].group_name = spawn_prefab_tests_group_name();
    g_suites[4].run_fn = run_spawn_prefab_tests_suite;
    g_suites[5].group_name = level_manager_tests_group_name();
    g_suites[5].run_fn = run_level_manager_tests_suite;
    g_suites[6].group_name = security_system_tests_group_name();
    g_suites[6].run_fn = run_security_system_tests_suite;
    g_suites[7].group_name = mech_tests_group_name();
    g_suites[7].run_fn = run_mech_tests_suite;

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

    if (!no_build) {
        printf("[integration] building %s binary via ./nob --debug%s\n",
               head_mode ? "debug" : "headless",
               head_mode ? "" : " --headless");
        if (!harness_build_game(head_mode)) {
            fprintf(stderr, "[integration] build failed\n");
            return 1;
        }
    }

    harness_set_default_head_mode(head_mode);

    if (junit && !ensure_dir_p(junit_dir)) {
        fprintf(stderr, "[integration] failed to create junit dir '%s': %s\n", junit_dir, strerror(errno));
        return 1;
    }

    if (selected_group_count > 0) {
        int final_rc = 0;
        for (size_t i = 0; i < selected_group_count; ++i) {
            const char *group_name = selected_groups[i];
            IntegrationSuite *suite = suite_for_group_name(group_name);
            if (!suite) {
                fprintf(stderr, "[integration] unknown group '%s'\n", group_name);
                return 2;
            }
            int rc = run_suite(suite, junit, junit_dir);
            if (final_rc == 0 && rc != 0) final_rc = rc;
        }
        return final_rc;
    }

    int final_rc = 0;
    for (size_t i = 0; i < sizeof(g_suites) / sizeof(g_suites[0]); ++i) {
        int rc = run_suite(&g_suites[i], junit, junit_dir);
        if (final_rc == 0 && rc != 0) final_rc = rc;
    }
    return final_rc;
}
