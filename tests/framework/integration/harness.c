#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif

#include "harness.h"

#include <errno.h>
#include <dirent.h>
#include <fcntl.h>
#include <regex.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/select.h>
#include <sys/time.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

static bool g_default_head_mode = false;
static bool g_assets_staged = false;
static char g_active_binary[1024] = {0};

static int stub_str_cmp(const void *a, const void *b)
{
    const char *sa = *(const char *const *)a;
    const char *sb = *(const char *const *)b;
    return strcmp(sa, sb);
}

bool harness_binary_path(bool head_mode, const char *const *stubs, char *out, size_t cap)
{
    if (!out || cap == 0) return false;

    const char *base = head_mode ? "game_debug" : "game_headless";
    int n = snprintf(out, cap, "./build/src/%s", base);
    if (n < 0 || (size_t)n >= cap) return false;

    if (!stubs || !stubs[0]) return true;

    const char *sorted[32];
    size_t count = 0;
    for (size_t i = 0; stubs[i] && count < sizeof(sorted) / sizeof(sorted[0]); ++i) {
        sorted[count++] = stubs[i];
    }
    if (count > 1) qsort(sorted, count, sizeof(sorted[0]), stub_str_cmp);

    int m = snprintf(out + n, cap - (size_t)n, "__stub");
    if (m < 0 || (size_t)(n + m) >= cap) return false;
    n += m;
    for (size_t i = 0; i < count; ++i) {
        m = snprintf(out + n, cap - (size_t)n, "-%s", sorted[i]);
        if (m < 0 || (size_t)(n + m) >= cap) return false;
        n += m;
    }
    return true;
}

void harness_set_active_binary(const char *path)
{
    if (!path) {
        g_active_binary[0] = '\0';
        return;
    }
    snprintf(g_active_binary, sizeof(g_active_binary), "%s", path);
}

static size_t stubs_len(const char *const *stubs)
{
    if (!stubs) return 0;
    size_t n = 0;
    while (stubs[n]) ++n;
    return n;
}

static void stubs_make_key(const char *const *stubs, char *out, size_t cap)
{
    out[0] = '\0';
    size_t n = stubs_len(stubs);
    if (n == 0) return;

    const char *sorted[16];
    if (n > sizeof(sorted) / sizeof(sorted[0])) n = sizeof(sorted) / sizeof(sorted[0]);
    for (size_t i = 0; i < n; ++i) sorted[i] = stubs[i];
    if (n > 1) qsort(sorted, n, sizeof(sorted[0]), stub_str_cmp);

    size_t pos = 0;
    for (size_t i = 0; i < n; ++i) {
        int w = snprintf(out + pos, cap - pos, "%s%s", i == 0 ? "" : "|", sorted[i]);
        if (w < 0 || (size_t)w >= cap - pos) { out[0] = '\0'; return; }
        pos += (size_t)w;
    }
}

bool harness_ensure_built(HarnessBuildCache *cache, bool head_mode, bool no_build,
                          const char *const *stubs)
{
    if (!cache) return false;

    const char *const *use_stubs = (stubs && stubs[0]) ? stubs : NULL;

    char key[128];
    stubs_make_key(use_stubs, key, sizeof(key));

    bool already_built = false;
    for (size_t i = 0; i < cache->count; ++i) {
        if (strcmp(cache->keys[i], key) == 0) { already_built = true; break; }
    }

    if (!already_built && !no_build) {
        printf("[integration] building binary for stubs={%s}\n", key[0] ? key : "(none)");
        if (!harness_build_game(head_mode, use_stubs)) {
            fprintf(stderr, "[integration] build failed for stubs={%s}\n", key[0] ? key : "(none)");
            return false;
        }
        if (cache->count < sizeof(cache->keys) / sizeof(cache->keys[0])) {
            snprintf(cache->keys[cache->count], sizeof(cache->keys[0]), "%s", key);
            cache->count++;
        }
    }

    char bin[1024];
    if (!harness_binary_path(head_mode, use_stubs, bin, sizeof(bin))) {
        fprintf(stderr, "[integration] failed to compute binary path for stubs={%s}\n", key);
        return false;
    }
    harness_set_active_binary(bin);
    return true;
}

static bool path_is_dir(const char *path)
{
    struct stat st;
    if (!path || stat(path, &st) != 0) return false;
    return S_ISDIR(st.st_mode);
}

static bool path_exists(const char *path)
{
    struct stat st;
    return path && stat(path, &st) == 0;
}

static bool ensure_dir_recursive(const char *path)
{
    if (!path || !path[0]) return false;
    if (path_is_dir(path)) return true;

    char buf[1024] = {0};
    size_t n = strlen(path);
    if (n >= sizeof(buf)) return false;
    memcpy(buf, path, n + 1);

    for (char *p = buf + 1; *p; ++p) {
        if (*p != '/') continue;
        *p = '\0';
        if (buf[0] && !path_is_dir(buf) && mkdir(buf, 0755) != 0 && errno != EEXIST) {
            return false;
        }
        *p = '/';
    }

    if (!path_is_dir(buf) && mkdir(buf, 0755) != 0 && errno != EEXIST) return false;
    return path_is_dir(buf);
}

static bool join_path(char *out, size_t out_cap, const char *a, const char *b)
{
    if (!out || out_cap == 0 || !a || !b) return false;
    int n = snprintf(out, out_cap, "%s/%s", a, b);
    return n > 0 && (size_t)n < out_cap;
}

static bool copy_file(const char *src, const char *dst, mode_t mode)
{
    int in_fd = open(src, O_RDONLY);
    if (in_fd < 0) return false;

    int out_fd = open(dst, O_WRONLY | O_CREAT | O_TRUNC, mode & 0777);
    if (out_fd < 0) {
        close(in_fd);
        return false;
    }

    char buf[8192];
    bool ok = true;
    for (;;) {
        ssize_t r = read(in_fd, buf, sizeof(buf));
        if (r < 0) {
            if (errno == EINTR) continue;
            ok = false;
            break;
        }
        if (r == 0) break;

        ssize_t off = 0;
        while (off < r) {
            ssize_t w = write(out_fd, buf + off, (size_t)(r - off));
            if (w < 0) {
                if (errno == EINTR) continue;
                ok = false;
                break;
            }
            off += w;
        }
        if (!ok) break;
    }

    if (close(out_fd) != 0) ok = false;
    close(in_fd);
    return ok;
}

static bool remove_tree(const char *path)
{
    struct stat st;
    if (stat(path, &st) != 0) return errno == ENOENT;
    if (!S_ISDIR(st.st_mode)) return unlink(path) == 0;

    DIR *dir = opendir(path);
    if (!dir) return false;

    bool ok = true;
    struct dirent *ent = NULL;
    while ((ent = readdir(dir)) != NULL) {
        if (strcmp(ent->d_name, ".") == 0 || strcmp(ent->d_name, "..") == 0) continue;

        char child[1024] = {0};
        if (!join_path(child, sizeof(child), path, ent->d_name)) {
            ok = false;
            break;
        }

        if (!remove_tree(child)) {
            ok = false;
            break;
        }
    }

    if (closedir(dir) != 0) ok = false;
    if (!ok) return false;
    return rmdir(path) == 0;
}

static bool copy_tree_recursive(const char *src_dir, const char *dst_dir)
{
    struct stat st;
    if (stat(src_dir, &st) != 0 || !S_ISDIR(st.st_mode)) return false;
    if (!ensure_dir_recursive(dst_dir)) return false;

    DIR *dir = opendir(src_dir);
    if (!dir) return false;

    bool ok = true;
    struct dirent *ent = NULL;
    while ((ent = readdir(dir)) != NULL) {
        if (strcmp(ent->d_name, ".") == 0 || strcmp(ent->d_name, "..") == 0) continue;

        char src_path[1024] = {0};
        char dst_path[1024] = {0};
        if (!join_path(src_path, sizeof(src_path), src_dir, ent->d_name) ||
            !join_path(dst_path, sizeof(dst_path), dst_dir, ent->d_name)) {
            ok = false;
            break;
        }

        struct stat ent_st;
        if (stat(src_path, &ent_st) != 0) {
            ok = false;
            break;
        }

        if (S_ISDIR(ent_st.st_mode)) {
            if (!copy_tree_recursive(src_path, dst_path)) {
                ok = false;
                break;
            }
        } else if (S_ISREG(ent_st.st_mode)) {
            if (!copy_file(src_path, dst_path, ent_st.st_mode)) {
                ok = false;
                break;
            }
        }
    }

    if (closedir(dir) != 0) ok = false;
    return ok;
}

static bool stage_integration_assets(void)
{
    const char *shared_assets = "assets";
    const char *test_assets = "tests/assets";
    const char *staged_root = "build/tests";
    const char *staged_assets = "build/tests/assets";

    if (!path_is_dir(shared_assets)) {
        fprintf(stderr, "[integration] missing shared assets dir: %s\n", shared_assets);
        return false;
    }
    if (!path_is_dir(test_assets)) {
        fprintf(stderr, "[integration] missing test assets dir: %s\n", test_assets);
        return false;
    }

    if (!ensure_dir_recursive(staged_root)) return false;
    if (path_exists(staged_assets) && !remove_tree(staged_assets)) return false;

    if (!copy_tree_recursive(shared_assets, staged_assets)) return false;
    if (!copy_tree_recursive(test_assets, staged_assets)) return false;
    return true;
}

static char *xstrdup(const char *s)
{
    size_t n = s ? strlen(s) : 0;
    char *p = (char *)malloc(n + 1);
    if (!p) return NULL;
    if (n > 0) memcpy(p, s, n);
    p[n] = '\0';
    return p;
}

static bool append_output(HarnessResult *out, const char *chunk, size_t n)
{
    char *new_output = (char *)realloc(out->output, out->output_len + n + 1);
    if (!new_output) return false;

    out->output = new_output;
    memcpy(out->output + out->output_len, chunk, n);
    out->output_len += n;
    out->output[out->output_len] = '\0';
    return true;
}

static char *build_wait_log_cmd(const char *pattern, unsigned ticks)
{
    if (!pattern) return NULL;

    size_t escaped_len = 0;
    for (const char *p = pattern; *p; ++p) {
        if (*p == '\\' || *p == '"') escaped_len += 2;
        else escaped_len += 1;
    }

    char ticks_buf[32] = {0};
    snprintf(ticks_buf, sizeof(ticks_buf), "%u", ticks);

    const char *prefix = "wait_log \"";
    const char *suffix = "\" ";

    size_t total = strlen(prefix) + escaped_len + strlen(suffix) + strlen(ticks_buf) + 1;
    char *cmd = (char *)malloc(total);
    if (!cmd) return NULL;

    char *w = cmd;
    memcpy(w, prefix, strlen(prefix));
    w += strlen(prefix);

    for (const char *p = pattern; *p; ++p) {
        if (*p == '\\' || *p == '"') {
            *w++ = '\\';
        }
        *w++ = *p;
    }

    memcpy(w, suffix, strlen(suffix));
    w += strlen(suffix);
    memcpy(w, ticks_buf, strlen(ticks_buf));
    w += strlen(ticks_buf);
    *w = '\0';

    return cmd;
}

static bool write_script_file(const TestScript *s, const char *path)
{
    FILE *f = fopen(path, "w");
    if (!f) return false;

    for (int i = 0; i < s->count; ++i) {
        if (!s->lines[i]) continue;
        if (fprintf(f, "%s\n", s->lines[i]) < 0) {
            fclose(f);
            return false;
        }
    }

    if (fclose(f) != 0) return false;
    return true;
}

static bool run_child_capture(const char *const argv[], int max_seconds, HarnessResult *out)
{
    int pipefd[2] = {-1, -1};
    if (pipe(pipefd) != 0) return false;

    pid_t pid = fork();
    if (pid < 0) {
        close(pipefd[0]);
        close(pipefd[1]);
        return false;
    }

    if (pid == 0) {
        dup2(pipefd[1], STDOUT_FILENO);
        dup2(pipefd[1], STDERR_FILENO);
        close(pipefd[0]);
        close(pipefd[1]);
        execv(argv[0], (char *const *)argv);
        perror("execv");
        _exit(127);
    }

    close(pipefd[1]);

    struct timeval start = {0};
    if (gettimeofday(&start, NULL) != 0) {
        close(pipefd[0]);
        kill(pid, SIGKILL);
        waitpid(pid, NULL, 0);
        return false;
    }

    bool child_done = false;
    int status = 0;

    for (;;) {
        fd_set rfds;
        FD_ZERO(&rfds);
        FD_SET(pipefd[0], &rfds);

        struct timeval timeout = {0};
        timeout.tv_sec = 1;
        timeout.tv_usec = 0;

        int sel = select(pipefd[0] + 1, &rfds, NULL, NULL, &timeout);
        if (sel < 0) {
            if (errno == EINTR) continue;
            close(pipefd[0]);
            kill(pid, SIGKILL);
            waitpid(pid, NULL, 0);
            return false;
        }

        if (sel > 0 && FD_ISSET(pipefd[0], &rfds)) {
            char buf[4096];
            ssize_t n = read(pipefd[0], buf, sizeof(buf));
            if (n < 0) {
                if (errno != EINTR) {
                    close(pipefd[0]);
                    kill(pid, SIGKILL);
                    waitpid(pid, NULL, 0);
                    return false;
                }
            } else if (n > 0) {
                if (!append_output(out, buf, (size_t)n)) {
                    close(pipefd[0]);
                    kill(pid, SIGKILL);
                    waitpid(pid, NULL, 0);
                    return false;
                }
            } else {
                break;
            }
        }

        if (!child_done) {
            pid_t wr = waitpid(pid, &status, WNOHANG);
            if (wr < 0) {
                close(pipefd[0]);
                kill(pid, SIGKILL);
                waitpid(pid, NULL, 0);
                return false;
            }
            if (wr == pid) child_done = true;
        }

        if (max_seconds > 0) {
            struct timeval now = {0};
            if (gettimeofday(&now, NULL) == 0) {
                long elapsed = (long)(now.tv_sec - start.tv_sec);
                if (elapsed >= max_seconds) {
                    out->timed_out = true;
                    kill(pid, SIGKILL);
                    waitpid(pid, &status, 0);
                    break;
                }
            }
        }
    }

    for (;;) {
        char buf[4096];
        ssize_t n = read(pipefd[0], buf, sizeof(buf));
        if (n > 0) {
            if (!append_output(out, buf, (size_t)n)) {
                close(pipefd[0]);
                return false;
            }
        } else {
            break;
        }
    }

    close(pipefd[0]);

    if (!child_done && !out->timed_out) {
        if (waitpid(pid, &status, 0) < 0) return false;
        child_done = true;
    }

    if (WIFEXITED(status)) {
        out->ran_to_completion = true;
        out->exit_code = WEXITSTATUS(status);
    } else if (WIFSIGNALED(status)) {
        out->ran_to_completion = false;
        out->exit_code = 128 + WTERMSIG(status);
    } else {
        out->ran_to_completion = false;
        out->exit_code = 1;
    }

    return true;
}

void test_script_init(TestScript *s)
{
    if (!s) return;
    s->lines = NULL;
    s->count = 0;
    s->cap = 0;
}

void test_script_free(TestScript *s)
{
    if (!s) return;
    for (int i = 0; i < s->count; ++i) {
        free(s->lines[i]);
    }
    free(s->lines);
    s->lines = NULL;
    s->count = 0;
    s->cap = 0;
}

bool test_script_add_cmd(TestScript *s, const char *cmd)
{
    if (!s || !cmd) return false;

    if (s->count >= s->cap) {
        int new_cap = (s->cap == 0) ? 16 : (s->cap * 2);
        char **new_lines = (char **)realloc(s->lines, (size_t)new_cap * sizeof(*new_lines));
        if (!new_lines) return false;
        s->lines = new_lines;
        s->cap = new_cap;
    }

    s->lines[s->count] = xstrdup(cmd);
    if (!s->lines[s->count]) return false;
    s->count += 1;
    return true;
}

bool test_script_add_cmdf(TestScript *s, const char *fmt, ...)
{
    if (!s || !fmt) return false;

    va_list ap;
    va_start(ap, fmt);
    va_list ap2;
    va_copy(ap2, ap);
    int n = vsnprintf(NULL, 0, fmt, ap);
    va_end(ap);
    if (n < 0) {
        va_end(ap2);
        return false;
    }

    char *buf = (char *)malloc((size_t)n + 1);
    if (!buf) {
        va_end(ap2);
        return false;
    }

    vsnprintf(buf, (size_t)n + 1, fmt, ap2);
    va_end(ap2);

    bool ok = test_script_add_cmd(s, buf);
    free(buf);
    return ok;
}

bool test_script_add_wait_log(TestScript *s, const char *pattern, unsigned ticks)
{
    char *line = build_wait_log_cmd(pattern, ticks);
    if (!line) return false;
    bool ok = test_script_add_cmd(s, line);
    free(line);
    return ok;
}

bool harness_run_script(const TestScript *s, const HarnessRunConfig *cfg, HarnessResult *out)
{
    if (!s || !cfg || !out || !cfg->map_path || cfg->map_path[0] == '\0') return false;
    if (!g_assets_staged) {
        if (!stage_integration_assets()) return false;
        g_assets_staged = true;
    }

    memset(out, 0, sizeof(*out));

    char tmp[] = "/tmp/ecoreclaimer_integration_script_XXXXXX";
    int fd = mkstemp(tmp);
    if (fd < 0) return false;
    close(fd);

    if (!write_script_file(s, tmp)) {
        unlink(tmp);
        return false;
    }

    const char *game_bin;
    char default_bin[1024];
    if (g_active_binary[0]) {
        game_bin = g_active_binary;
    } else {
        if (!harness_binary_path(cfg->head_mode, NULL, default_bin, sizeof(default_bin))) {
            unlink(tmp);
            return false;
        }
        game_bin = default_bin;
    }
    char cmd_buf[1024] = {0};
    if (snprintf(cmd_buf, sizeof(cmd_buf), "run exec_file %s", tmp) >= (int)sizeof(cmd_buf)) {
        unlink(tmp);
        return false;
    }

    char time_scale_cmd[64] = {0};
    snprintf(time_scale_cmd, sizeof(time_scale_cmd), "set engine_time_scale %g", (double)cfg->time_scale);

    const char *argv[] = {
        game_bin,
        "--set-work-dir",
        "build/tests",
        "--custom-tmx",
        cfg->map_path,
        "--cmd",
        time_scale_cmd,
        "--cmd",
        cmd_buf,
        NULL,
    };

    bool ok = run_child_capture(argv, cfg->max_seconds, out);
    unlink(tmp);
    return ok;
}

void harness_result_free(HarnessResult *r)
{
    if (!r) return;
    free(r->output);
    r->output = NULL;
    r->output_len = 0;
    r->exit_code = 0;
    r->ran_to_completion = false;
    r->timed_out = false;
}

bool harness_output_contains(const HarnessResult *r, const char *needle)
{
    if (!r || !needle || !r->output) return false;
    return strstr(r->output, needle) != NULL;
}

bool harness_output_regex(const HarnessResult *r, const char *pattern)
{
    if (!r || !pattern || !r->output) return false;

    regex_t re;
    int rc = regcomp(&re, pattern, REG_EXTENDED | REG_NEWLINE);
    if (rc != 0) return false;

    rc = regexec(&re, r->output, 0, NULL, 0);
    regfree(&re);

    return rc == 0;
}

bool harness_build_game(bool head_mode, const char *const *stubs)
{
    const char *argv[32];
    size_t n = 0;
    argv[n++] = "./nob";
    argv[n++] = "--debug";
    if (!head_mode) argv[n++] = "--headless";
    if (stubs) {
        for (size_t i = 0; stubs[i]; ++i) {
            if (n + 3 >= sizeof(argv) / sizeof(argv[0])) return false;
            argv[n++] = "--stub";
            argv[n++] = stubs[i];
        }
    }
    argv[n] = NULL;

    HarnessResult ignored = {0};
    bool ok = run_child_capture(argv, 120, &ignored);
    int exit_code = ignored.exit_code;
    harness_result_free(&ignored);

    return ok && exit_code == 0;
}

void harness_set_default_head_mode(bool head_mode)
{
    g_default_head_mode = head_mode;
}

bool harness_get_default_head_mode(void)
{
    return g_default_head_mode;
}
