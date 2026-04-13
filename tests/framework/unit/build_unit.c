#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif

#define NOB_IMPLEMENTATION
#include "../../../third_party/nob.h"

#include <dirent.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

typedef struct {
    const char *name;
    const char *build_src;
    const char *tool_out;
} Unit_Build;

static const Unit_Build UNIT_BUILDS[] = {
    {"camera", "tests/engine/unit/core/camera/build_camera.c", "build/tests/bin/build_camera"},
    {"bump_alloc", "tests/engine/unit/asset/bump_alloc/build_bump_alloc.c", "build/tests/bin/build_bump_alloc"},
    {"asset", "tests/engine/unit/asset/build_asset.c", "build/tests/bin/build_asset"},
    {"toast", "tests/engine/unit/core/toast/build_toast.c", "build/tests/bin/build_toast"},
    {"logger", "tests/engine/unit/core/logger/build_logger.c", "build/tests/bin/build_logger"},
    {"dynarray", "tests/engine/unit/core/dynarray/build_dynarray.c", "build/tests/bin/build_dynarray"},
    {"input", "tests/engine/unit/core/input/build_input.c", "build/tests/bin/build_input"},
    {"debug_hotkeys", "tests/engine/unit/core/debug_hotkeys/build_debug_hotkeys.c", "build/tests/bin/build_debug_hotkeys"},
    {"debug_str", "tests/engine/unit/core/debug_str/build_debug_str.c", "build/tests/bin/build_debug_str"},
    {"time", "tests/engine/unit/core/time/build_time.c", "build/tests/bin/build_time"},
    {"app", "tests/engine/unit/app/build_app.c", "build/tests/bin/build_app"},
    {"engine", "tests/engine/unit/core/engine/build_engine.c", "build/tests/bin/build_engine"},
    {"ecs_proximity", "tests/engine/unit/ecs/proximity/build_ecs_proximity.c", "build/tests/bin/build_ecs_proximity"},
    {"ecs_physics", "tests/engine/unit/ecs/physics/build_ecs_physics.c", "build/tests/bin/build_ecs_physics"},
    {"ecs_anim", "tests/engine/unit/ecs/anim/build_ecs_anim.c", "build/tests/bin/build_ecs_anim"},
    {"ecs_core", "tests/engine/unit/ecs/core/build_ecs_core.c", "build/tests/bin/build_ecs_core"},
    {"pf_loading", "tests/engine/unit/ecs/pf_loading/build_pf_loading.c", "build/tests/bin/build_pf_loading"},
    {"ecs_registration", "tests/engine/unit/ecs/registration/build_ecs_registration.c", "build/tests/bin/build_ecs_registration"},
    {"name_entity_map", "tests/engine/unit/services/name_entity_map/build_name_entity_map.c", "build/tests/bin/build_name_entity_map"},
    {"room_entity_map", "tests/engine/unit/services/room_entity_map/build_room_entity_map.c", "build/tests/bin/build_room_entity_map"},
    {"room_graph", "tests/engine/unit/services/room_graph/build_room_graph.c", "build/tests/bin/build_room_graph"},
    {"navigation_services", "tests/engine/unit/services/navigation/build_navigation_services.c", "build/tests/bin/build_navigation_services"},
    {"headless_backends", "tests/engine/unit/backends/build_headless_backends.c", "build/tests/bin/build_headless_backends"},
    {"opengl_backends", "tests/engine/unit/backends/build_opengl_backends.c", "build/tests/bin/build_opengl_backends"},
    {"raylib_backends", "tests/engine/unit/backends/build_raylib_backends.c", "build/tests/bin/build_raylib_backends"},
    {"tiled", "tests/engine/unit/tiled/build_tiled.c", "build/tests/bin/build_tiled"},
    {"effects", "tests/engine/unit/effects/build_effects.c", "build/tests/bin/build_effects"},
    {"world", "tests/engine/unit/world/build_world.c", "build/tests/bin/build_world"},
    {"ecs_game_systems", "tests/game/unit/ecs/game_systems/build_ecs_game_systems.c", "build/tests/bin/build_ecs_game_systems"},
    {"ecs_liftable", "tests/game/unit/ecs/liftable/build_ecs_liftable.c", "build/tests/bin/build_ecs_liftable"},
    {"prefab", "tests/game/unit/prefab/build_prefab.c", "build/tests/bin/build_prefab"},
    {"door_registry", "tests/game/unit/doors/build_door_registry.c", "build/tests/bin/build_door_registry"},
    {"level_manager", "tests/game/unit/level/build_level_manager.c", "build/tests/bin/build_level_manager"},
    {"proc_gen", "tests/game/unit/proc_gen/build_proc_gen.c", "build/tests/bin/build_proc_gen"},
};

static bool ensure_dir_p(const char *path)
{
    Nob_Cmd cmd = {0};
    nob_cmd_append(&cmd, "mkdir", "-p", path);
    return nob_cmd_run_sync_and_reset(&cmd);
}

static bool clean_junit_xmls(const char *dir)
{
    DIR *d = opendir(dir);
    if (!d) return true;

    struct dirent *ent = NULL;
    while ((ent = readdir(d)) != NULL) {
        const char *name = ent->d_name;
        size_t len = strlen(name);
        if (len < 5 || strcmp(name + len - 4, ".xml") != 0) continue;

        char path[1024];
        int wrote = snprintf(path, sizeof(path), "%s/%s", dir, name);
        if (wrote < 0 || (size_t)wrote >= sizeof(path)) {
            closedir(d);
            return false;
        }
        if (unlink(path) != 0) {
            closedir(d);
            return false;
        }
    }

    closedir(d);
    return true;
}

static bool compile_exe(const char *cc, const char *cflags, const char *includes, const char *src, const char *out, const char *ldflags)
{
    Nob_Cmd cmd = {0};
    nob_cmd_append(&cmd, "sh", "-lc",
        nob_temp_sprintf("%s %s %s %s -o %s %s",
            cc,
            cflags ? cflags : "",
            includes ? includes : "",
            src,
            out,
            ldflags ? ldflags : ""
        )
    );
    return nob_cmd_run_sync_and_reset(&cmd);
}

static bool build_tool(const char *cc, const char *src, const char *out)
{
    const char *cflags = "-std=c99 -Wall -Wextra -O0 -g -D_POSIX_C_SOURCE=200809L";
    return compile_exe(cc, cflags, NULL, src, out, NULL);
}

static bool run_tool(const char *tool_path, const char *arg)
{
    Nob_Cmd cmd = {0};
    nob_cmd_append(&cmd, tool_path);
    if (arg && arg[0] != '\0') {
        nob_cmd_append(&cmd, arg);
    }
    return nob_cmd_run_sync_and_reset(&cmd);
}

static bool build_and_run_unit_tool(const char *cc, const char *build_src, const char *tool_out, bool coverage)
{
    if (!build_tool(cc, build_src, tool_out)) return false;
    if (!run_tool(tool_out, coverage ? "--coverage" : NULL)) return false;
    return true;
}

/** When group_count is 0, build all unit plugin targets. Otherwise only build
 *  entries whose `name` matches a selected --group (short id or tests_<id> like the .so). */
static bool unit_build_matches_selected_groups(const Unit_Build *ub, const char **group_names, size_t group_count)
{
    if (group_count == 0) return true;
    if (!ub || !ub->name) return false;
    static const char prefix[] = "tests_";
    const size_t prefix_len = sizeof(prefix) - 1;
    for (size_t g = 0; g < group_count; ++g) {
        const char *gn = group_names[g];
        if (!gn || gn[0] == '\0') continue;
        if (strcmp(ub->name, gn) == 0) return true;
        if (strncmp(gn, prefix, prefix_len) == 0 && strcmp(ub->name, gn + prefix_len) == 0) return true;
    }
    return false;
}

int main(int argc, char **argv)
{
    NOB_GO_REBUILD_URSELF(argc, argv);

    bool run_tests = false;
    bool coverage = false;
    bool verbose = false;
    bool junit = false;
    const char *junit_dir = "build/tests/junit/unit";
    const char *group_names[64] = {0};
    size_t group_count = 0;
    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--run") == 0) run_tests = true;
        else if (strcmp(argv[i], "--coverage") == 0) coverage = true;
        else if (strcmp(argv[i], "--verbose") == 0) verbose = true;
        else if (strcmp(argv[i], "--junit") == 0) junit = true;
        else if (strcmp(argv[i], "--junit-dir") == 0 && i + 1 < argc) {
            junit = true;
            junit_dir = argv[++i];
        } else if (strcmp(argv[i], "--group") == 0 && i + 1 < argc) {
            run_tests = true;
            if (group_count >= (sizeof(group_names) / sizeof(group_names[0]))) {
                fprintf(stderr, "[unit] too many --group arguments (max 64)\n");
                return 2;
            }
            group_names[group_count++] = argv[++i];
        } else {
            fprintf(stderr, "[unit] unknown argument '%s'\n", argv[i]);
            return 2;
        }
    }
    if (coverage) run_tests = true;

    nob_minimal_log_level = verbose ? NOB_INFO : NOB_WARNING;

    if (!nob_mkdir_if_not_exists("build")) return 1;
    if (!nob_mkdir_if_not_exists("build/tests")) return 1;
    if (!nob_mkdir_if_not_exists("build/tests/bin")) return 1;
    if (!nob_mkdir_if_not_exists("build/tests/gen")) return 1;
    if (!nob_mkdir_if_not_exists("build/tests/obj")) return 1;
    if (!nob_mkdir_if_not_exists("build/tests/plugins")) return 1;
    if (coverage) {
        if (!nob_mkdir_if_not_exists("build/tests/coverage")) return 1;
        Nob_Cmd clean = {0};
        nob_cmd_append(&clean, "sh", "-lc",
            "rm -f build/tests/obj/*/*.gcda build/tests/obj/*/*.gcno build/tests/obj/*/*.gcov");
        if (!nob_cmd_run_sync_and_reset(&clean)) return 1;
    }

    {
        Nob_Cmd clean = {0};
        nob_cmd_append(&clean, "sh", "-lc", "rm -f build/tests/plugins/*.so build/tests/gen/tests_*_runner.c");
        if (!nob_cmd_run_sync_and_reset(&clean)) return 1;
    }

    const char *cc = getenv("CC");
    if (!cc || cc[0] == '\0') cc = "cc";

    if (!compile_exe(
            cc,
            coverage
                ? "-std=c99 -Wall -Wextra -O0 -g --coverage -D_POSIX_C_SOURCE=200809L"
                : "-std=c99 -Wall -Wextra -O0 -g -D_POSIX_C_SOURCE=200809L",
            "-I tests/framework/unit -I tests/framework/junit",
            "tests/framework/unit/test_all.c tests/framework/junit/junit_report.c",
            "build/tests/unit_tests",
            "-ldl"
        )) {
        return 1;
    }

    for (size_t i = 0; i < sizeof(UNIT_BUILDS) / sizeof(UNIT_BUILDS[0]); ++i) {
        if (!unit_build_matches_selected_groups(&UNIT_BUILDS[i], group_names, group_count)) continue;
        if (!build_and_run_unit_tool(cc, UNIT_BUILDS[i].build_src, UNIT_BUILDS[i].tool_out, coverage)) return 1;
    }

    if (run_tests) {
        if (junit) {
            if (!ensure_dir_p(junit_dir)) return 1;
            if (!clean_junit_xmls(junit_dir)) return 1;
        }
        Nob_Cmd cmd = {0};
        nob_cmd_append(&cmd, "build/tests/unit_tests");
        if (junit) {
            nob_cmd_append(&cmd, "--junit-dir", junit_dir);
        }
        for (size_t i = 0; i < group_count; ++i) {
            if (group_names[i] && group_names[i][0] != '\0') {
                nob_cmd_append(&cmd, "--group", group_names[i]);
            }
        }
        if (!nob_cmd_run_sync_and_reset(&cmd)) return 1;
    }

    if (coverage) {
        const char *cover_cmd =
            "set -euo pipefail; "
            "exec 2> >(grep -v 'Duplicate specification' >&2); "
            "if command -v lcov >/dev/null 2>&1 && command -v genhtml >/dev/null 2>&1; then "
            "  python3 - <<'PY'\n"
            "import os, subprocess\n"
            "cc = os.environ.get('CC', 'cc')\n"
            "base_flags = [\n"
            "  '-std=c99', '-Wall', '-Wextra', '-O0', '-g', '--coverage', '-fPIC', '-D_POSIX_C_SOURCE=200809L',\n"
            "  '-I', 'src', '-I', 'third_party/raylib/src', '-I', 'third_party/xml.c/src', '-I', 'third_party/Unity/src'\n"
            "]\n"
            "out_dir = 'build/tests/obj/fullsrc'\n"
            "os.makedirs(out_dir, exist_ok=True)\n"
            "for root, _, files in os.walk('src'):\n"
            "    for name in files:\n"
            "        if not name.endswith('.c'):\n"
            "            continue\n"
            "        src = os.path.join(root, name)\n"
            "        stem = ''.join(ch if ch.isalnum() else '_' for ch in src)\n"
            "        obj = os.path.join(out_dir, stem + '.o')\n"
            "        cmd = [cc, *base_flags, '-c', src, '-o', obj]\n"
            "        subprocess.run(cmd, check=False, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)\n"
            "PY\n"
            "  lcov --rc geninfo_unexecuted_blocks=1 --capture --initial --directory build/tests/obj --output-file build/tests/coverage/lcov.base.info >/dev/null; "
            "  lcov --rc geninfo_unexecuted_blocks=1 --capture --directory build/tests/obj --output-file build/tests/coverage/lcov.run.info >/dev/null; "
            "  lcov -a build/tests/coverage/lcov.base.info -a build/tests/coverage/lcov.run.info -o build/tests/coverage/lcov.info >/dev/null; "
            "  lcov --rc geninfo_unexecuted_blocks=1 --remove build/tests/coverage/lcov.info '*/third_party/*' '*/tests/*' --output-file build/tests/coverage/lcov.info.cleaned >/dev/null; "
            "  genhtml build/tests/coverage/lcov.info.cleaned --output-directory build/tests/coverage/html --prefix \"$PWD\" >/dev/null; "
            "  echo \"[coverage] HTML: build/tests/coverage/html/index.html\"; "
            "else "
            "  echo \"[coverage] Install lcov+genhtml to generate HTML (coverage data is in build/tests/obj).\"; "
            "fi";
        Nob_Cmd cmd = {0};
        nob_cmd_append(&cmd, "bash", "-lc", cover_cmd);
        if (!nob_cmd_run_sync_and_reset(&cmd)) return 1;
    }

    return 0;
}
