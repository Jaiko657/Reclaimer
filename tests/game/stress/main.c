#include "harness.h"
#include "junit_report.h"
#include "unity.h"

#include <errno.h>
#include <fcntl.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

void setUp(void) {}
void tearDown(void) {}

const char *nav_stress_test_group_name(void);
int run_nav_stress_test_suite(void);

/* NULL-terminated stub list for the suite (matches integration runner). */
static const char *const k_stubs[] = { NULL };

static void usage(const char *argv0)
{
    fprintf(stderr,
            "Usage: %s [--head] [--no-build] [--junit] [--junit-dir path]\n",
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

typedef int (*SuiteRunFn)(void);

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

int main(int argc, char **argv)
{
    bool head_mode = false;
    bool no_build = false;
    bool junit = false;
    const char *junit_dir = "build/tests/junit/stress";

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
        fprintf(stderr, "[stress] failed to create junit dir '%s': %s\n",
                junit_dir, strerror(errno));
        return 1;
    }

    HarnessBuildCache cache = {0};
    if (!harness_ensure_built(&cache, head_mode, no_build, k_stubs)) return 1;

    const char *name = nav_stress_test_group_name();
    print_group_banner(name);

    if (!junit) return run_nav_stress_test_suite();

    char *captured = NULL;
    size_t captured_len = 0;
    int rc = run_with_capture(run_nav_stress_test_suite, &captured, &captured_len);

    char xml_path[1024];
    snprintf(xml_path, sizeof(xml_path), "%s/%s.xml", junit_dir, name);

    char err_buf[256] = {0};
    bool ok = junit_report_write_from_unity_output(
        name, captured ? captured : "", rc, xml_path, err_buf, sizeof(err_buf));
    free(captured);

    if (!ok) {
        fprintf(stderr, "[stress] junit write failed for %s: %s\n",
                name, err_buf[0] ? err_buf : "unknown");
        return rc != 0 ? rc : 1;
    }
    return rc;
}
