#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif

#define NOB_IMPLEMENTATION
#include "../../../third_party/nob.h"

#include <string.h>

static bool ensure_dir_p(const char *path)
{
    Nob_Cmd cmd = {0};
    nob_cmd_append(&cmd, "mkdir", "-p", path);
    return nob_cmd_run_sync_and_reset(&cmd);
}

static bool compile_integration_runner(const char *cc)
{
    Nob_Cmd cmd = {0};
    nob_cmd_append(
        &cmd,
        cc,
        "-std=c99",
        "-Wall",
        "-Wextra",
        "-O0",
        "-g",
        "-D_POSIX_C_SOURCE=200809L",
        "-I", "third_party/Unity/src",
        "-I", "tests/game/integration",
        "-I", "tests/framework/integration",
        "-I", "tests/framework/junit",
        "tests/game/integration/main.c",
        "tests/game/integration/nav_tests.c",
        "tests/game/integration/door_tests.c",
        "tests/game/integration/drone_tests.c",
        "tests/game/integration/thief_tests.c",
        "tests/game/integration/spawn_prefab_tests.c",
        "tests/game/integration/level_manager_tests.c",
        "tests/game/integration/security_system_tests.c",
        "tests/game/integration/mech_tests.c",
        "tests/game/integration/grav_gun_tests.c",
        "tests/game/integration/emp_tests.c",
        "tests/game/integration/inventory_tests.c",
        "tests/framework/integration/harness.c",
        "tests/framework/junit/junit_report.c",
        "third_party/Unity/src/unity.c",
        "-o", "build/tests/game/integration_tests"
    );
    return nob_cmd_run_sync_and_reset(&cmd);
}

int main(int argc, char **argv)
{
    NOB_GO_REBUILD_URSELF(argc, argv);

    bool run_tests = false;
    bool head_mode = false;
    bool no_build = false;
    bool junit = false;
    const char *junit_dir = "build/tests/junit/integration";
    const char *group_names[64] = {0};
    size_t group_count = 0;

    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--run") == 0) run_tests = true;
        else if (strcmp(argv[i], "--head") == 0) {
            run_tests = true;
            head_mode = true;
        } else if (strcmp(argv[i], "--no-build") == 0) no_build = true;
        else if (strcmp(argv[i], "--junit") == 0) {
            junit = true;
            run_tests = true;
        } else if (strcmp(argv[i], "--junit-dir") == 0 && i + 1 < argc) {
            junit = true;
            run_tests = true;
            junit_dir = argv[++i];
        } else if (strcmp(argv[i], "--group") == 0 && i + 1 < argc) {
            run_tests = true;
            if (group_count >= (sizeof(group_names) / sizeof(group_names[0]))) {
                fprintf(stderr, "[integration] too many --group arguments (max 64)\n");
                return 2;
            }
            group_names[group_count++] = argv[++i];
        }
    }

    if (!nob_mkdir_if_not_exists("build")) return 1;
    if (!nob_mkdir_if_not_exists("build/tests")) return 1;
    if (!nob_mkdir_if_not_exists("build/tests/game")) return 1;

    if (!no_build) {
        const char *cc = getenv("CC");
        if (!cc || cc[0] == '\0') cc = "cc";
        if (!compile_integration_runner(cc)) return 1;
    }

    if (run_tests) {
        if (junit) {
            if (!ensure_dir_p(junit_dir)) return 1;
        }
        Nob_Cmd run = {0};
        nob_cmd_append(&run, "build/tests/game/integration_tests");
        if (head_mode) nob_cmd_append(&run, "--head");
        if (no_build) nob_cmd_append(&run, "--no-build");
        if (junit) {
            nob_cmd_append(&run, "--junit");
            nob_cmd_append(&run, "--junit-dir", junit_dir);
        }
        for (size_t i = 0; i < group_count; ++i) {
            if (group_names[i] && group_names[i][0] != '\0') {
                nob_cmd_append(&run, "--group", group_names[i]);
            }
        }
        if (!nob_cmd_run_sync_and_reset(&run)) return 1;
    }

    return 0;
}
