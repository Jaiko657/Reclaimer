#include "plugin_api.h"
#include "junit_report.h"

#include <dirent.h>
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

typedef struct {
    char **items;
    size_t count;
    size_t cap;
} Str_List;

static bool cstr_ends_with(const char *s, const char *suffix)
{
    if (!s || !suffix) return false;
    size_t n = strlen(s);
    size_t m = strlen(suffix);
    if (m > n) return false;
    return memcmp(s + (n - m), suffix, m) == 0;
}

static void str_list_push(Str_List *list, const char *s)
{
    if (list->count >= list->cap) {
        size_t new_cap = (list->cap == 0) ? 16 : list->cap * 2;
        char **new_items = (char **)realloc(list->items, new_cap * sizeof(*new_items));
        if (!new_items) return;
        list->items = new_items;
        list->cap = new_cap;
    }
    list->items[list->count++] = strdup(s);
}

static int cmp_cstrs(const void *a, const void *b)
{
    const char *sa = *(const char *const *)a;
    const char *sb = *(const char *const *)b;
    return strcmp(sa, sb);
}

static void str_list_free(Str_List *list)
{
    for (size_t i = 0; i < list->count; ++i) free(list->items[i]);
    free(list->items);
    list->items = NULL;
    list->count = 0;
    list->cap = 0;
}

static void usage(const char *argv0)
{
    fprintf(stderr,
        "Usage: %s [--group suite|tests_suite]... [--verbose] [--junit-dir path]\n",
        argv0
    );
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

static bool plugin_file_matches_group(const char *plugin_file, const char *group_name)
{
    if (!plugin_file || !group_name) return false;
    size_t file_len = strlen(plugin_file);
    size_t group_len = strlen(group_name);
    if (file_len < 3) return false;
    if (memcmp(plugin_file + (file_len - 3), ".so", 3) != 0) return false;
    size_t base_len = file_len - 3;
    /* Full basename match, e.g. tests_ecs_anim.so + group tests_ecs_anim */
    if (group_len == base_len && memcmp(plugin_file, group_name, group_len) == 0) return true;
    /* Plugins are tests_<suite>.so; allow --group <suite> e.g. ecs_anim */
    static const char prefix[] = "tests_";
    const size_t prefix_len = sizeof(prefix) - 1;
    if (base_len > prefix_len && memcmp(plugin_file, prefix, prefix_len) == 0) {
        const char *id = plugin_file + prefix_len;
        size_t id_len = base_len - prefix_len;
        if (group_len == id_len && memcmp(id, group_name, group_len) == 0) return true;
    }
    return false;
}

static bool group_matches_any_plugin(const char *group_name, const Str_List *plugins)
{
    for (size_t i = 0; i < plugins->count; ++i) {
        if (plugin_file_matches_group(plugins->items[i], group_name)) return true;
    }
    return false;
}

static bool plugin_matches_any_group(const char *plugin_file, const Str_List *groups)
{
    for (size_t i = 0; i < groups->count; ++i) {
        if (plugin_file_matches_group(plugin_file, groups->items[i])) return true;
    }
    return false;
}

static int run_suite_with_capture(tests_run_fn run_fn, int argc, char **argv, char **captured_text, size_t *captured_len)
{
    *captured_text = NULL;
    *captured_len = 0;

    FILE *capture = tmpfile();
    if (!capture) {
        return run_fn(argc, argv);
    }

    int saved_stdout = dup(STDOUT_FILENO);
    int saved_stderr = dup(STDERR_FILENO);
    if (saved_stdout < 0 || saved_stderr < 0) {
        if (saved_stdout >= 0) close(saved_stdout);
        if (saved_stderr >= 0) close(saved_stderr);
        fclose(capture);
        return run_fn(argc, argv);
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
        return run_fn(argc, argv);
    }

    int rc = run_fn(argc, argv);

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
    const char *plugins_dir = "build/tests/plugins";
    const char *junit_dir = NULL;
    bool verbose = false;
    Str_List selected_groups = {0};

    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--verbose") == 0) verbose = true;
        else if (strcmp(argv[i], "--group") == 0 && i + 1 < argc) {
            str_list_push(&selected_groups, argv[++i]);
        }
        else if (strcmp(argv[i], "--junit-dir") == 0 && i + 1 < argc) {
            junit_dir = argv[++i];
        } else if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
            usage(argv[0]);
            return 0;
        } else {
            usage(argv[0]);
            str_list_free(&selected_groups);
            return 2;
        }
    }

    if (junit_dir && !ensure_dir_p(junit_dir)) {
        fprintf(stderr, "Failed to create junit dir '%s': %s\n", junit_dir, strerror(errno));
        return 1;
    }

    DIR *dir = opendir(plugins_dir);
    if (!dir) {
        fprintf(stderr, "Failed to open plugins dir '%s': %s\n", plugins_dir, strerror(errno));
        return 1;
    }

    Str_List plugins = {0};
    struct dirent *ent = NULL;
    while ((ent = readdir(dir)) != NULL) {
        if (!cstr_ends_with(ent->d_name, ".so")) continue;
        str_list_push(&plugins, ent->d_name);
    }
    closedir(dir);

    if (plugins.count == 0) {
        fprintf(stderr, "No plugins found in '%s'\n", plugins_dir);
        str_list_free(&selected_groups);
        str_list_free(&plugins);
        return 1;
    }

    qsort(plugins.items, plugins.count, sizeof(*plugins.items), cmp_cstrs);

    for (size_t i = 0; i < selected_groups.count; ++i) {
        if (!group_matches_any_plugin(selected_groups.items[i], &plugins)) {
            fprintf(stderr, "[unit] unknown group '%s'\n", selected_groups.items[i]);
            str_list_free(&selected_groups);
            str_list_free(&plugins);
            return 2;
        }
    }

    int failures = 0;
    for (size_t i = 0; i < plugins.count; ++i) {
        const char *fname = plugins.items[i];
        if (selected_groups.count > 0 && !plugin_matches_any_group(fname, &selected_groups)) {
            continue;
        }
        char path[512];
        snprintf(path, sizeof(path), "%s/%s", plugins_dir, fname);

        if (verbose) printf("[test_all] loading %s\n", path);
        void *handle = dlopen(path, RTLD_NOW | RTLD_LOCAL);
        if (!handle) {
            fprintf(stderr, "dlopen failed for %s: %s\n", path, dlerror());
            failures++;
            continue;
        }

        char sym[256];
        size_t len = strlen(fname);
        if (len < 4 || len >= sizeof(sym) - 5) {
            fprintf(stderr, "Invalid plugin name: %s\n", fname);
            dlclose(handle);
            failures++;
            continue;
        }
        memcpy(sym, fname, len - 3);
        sym[len - 3] = '\0';
        strncat(sym, "_run", sizeof(sym) - strlen(sym) - 1);

        char suite_name[256];
        memcpy(suite_name, fname, len - 3);
        suite_name[len - 3] = '\0';

        dlerror();
        tests_run_fn run_fn = (tests_run_fn)dlsym(handle, sym);
        const char *err = dlerror();
        if (err) {
            fprintf(stderr, "dlsym failed for %s in %s: %s\n", sym, path, err);
            dlclose(handle);
            failures++;
            continue;
        }

        if (verbose) printf("[test_all] running %s\n", sym);
        print_group_banner(suite_name);
        char *captured_text = NULL;
        size_t captured_len = 0;
        int rc = junit_dir
            ? run_suite_with_capture(run_fn, argc, argv, &captured_text, &captured_len)
            : run_fn(argc, argv);

        if (junit_dir) {
            char junit_path[1024];
            snprintf(junit_path, sizeof(junit_path), "%s/%s.xml", junit_dir, suite_name);

            char err_buf[256] = {0};
            if (!junit_report_write_from_unity_output(
                    suite_name,
                    captured_text ? captured_text : "",
                    rc,
                    junit_path,
                    err_buf,
                    sizeof(err_buf)
                )) {
                fprintf(stderr, "[test_all] junit write failed for %s: %s\n", suite_name, err_buf[0] ? err_buf : "unknown");
                failures++;
            }
            free(captured_text);
        }

        if (rc != 0) {
            fprintf(stderr, "[test_all] %s failed with code %d\n", sym, rc);
            failures++;
        }
        dlclose(handle);
    }

    str_list_free(&selected_groups);
    str_list_free(&plugins);
    return failures == 0 ? 0 : 1;
}
