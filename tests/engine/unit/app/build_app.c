#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif

#define NOB_IMPLEMENTATION
#include "../../../../third_party/nob.h"

#include "../../../framework/unit/runner_gen.c"

#include <string.h>

static const char *sanitize_path_for_obj(const char *path)
{
    Nob_String_Builder sb = {0};
    for (const char *p = path; p && *p; ++p) {
        char c = *p;
        if ((c >= 'a' && c <= 'z') ||
            (c >= 'A' && c <= 'Z') ||
            (c >= '0' && c <= '9'))
        {
            nob_sb_append_buf(&sb, &c, 1);
        } else {
            char u = '_';
            nob_sb_append_buf(&sb, &u, 1);
        }
    }
    nob_sb_append_null(&sb);
    return sb.items;
}

static bool compile_obj(const char *cc, const char *cflags, const char *includes, const char *src, const char *obj)
{
    Nob_Cmd cmd = {0};
    nob_cmd_append(&cmd, "sh", "-lc",
        nob_temp_sprintf("%s %s %s -c %s -o %s",
            cc,
            cflags ? cflags : "",
            includes ? includes : "",
            src,
            obj
        )
    );
    return nob_cmd_run_sync_and_reset(&cmd);
}

static void sb_append_paths(Nob_String_Builder *sb, const Nob_File_Paths *paths)
{
    for (size_t i = 0; i < paths->count; ++i) {
        nob_sb_append_cstr(sb, paths->items[i]);
        nob_sb_append_cstr(sb, " ");
    }
}

int main(int argc, char **argv)
{
    NOB_GO_REBUILD_URSELF(argc, argv);

    bool coverage = false;
    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--coverage") == 0) coverage = true;
    }

    if (!nob_mkdir_if_not_exists("build/tests")) return 1;
    if (!nob_mkdir_if_not_exists("build/tests/gen")) return 1;
    if (!nob_mkdir_if_not_exists("build/tests/obj")) return 1;
    if (!nob_mkdir_if_not_exists("build/tests/obj/app")) return 1;
    if (!nob_mkdir_if_not_exists("build/tests/plugins")) return 1;

    Nob_File_Paths test_sources = {0};
    nob_da_append(&test_sources, "tests/engine/unit/app/test_engine_app.c");
    nob_da_append(&test_sources, "tests/engine/unit/app/test_engine_scheduler.c");
    nob_da_append(&test_sources, "tests/engine/unit/app/test_engine_scenes.c");
    nob_da_append(&test_sources, "tests/engine/unit/app/test_engine_phase.c");

    const char *runner_path = "build/tests/gen/tests_app_runner.c";
    if (!generate_unity_runner("app", &test_sources, runner_path)) return 1;

    const char *cc = getenv("CC");
    if (!cc || cc[0] == '\0') cc = "cc";

    const char *includes =
        "-I third_party/Unity/src "
        "-I src "
        "-I tests/engine/unit/app "
        "-I tests/engine/unit/core/engine "
        "-I tests/framework/unit";
    const char *cflags = coverage
        ? "-std=c99 -Wall -Wextra -O0 -g -fPIC --coverage -DENGINE_APP_TESTS_USE_REAL_SCENES -DENGINE_APP_TESTS_USE_REAL_SCHEDULER -DENGINE_APP_TESTS_USE_REAL_PHASE "
        : "-std=c99 -Wall -Wextra -O0 -g -fPIC -DENGINE_APP_TESTS_USE_REAL_SCENES -DENGINE_APP_TESTS_USE_REAL_SCHEDULER -DENGINE_APP_TESTS_USE_REAL_PHASE ";

    Nob_File_Paths sources = {0};
    nob_da_append(&sources, "third_party/Unity/src/unity.c");
    nob_da_append(&sources, "src/engine/app/engine_manager/engine_manager.c");
    nob_da_append(&sources, "src/engine/app/engine_scheduler/engine_scheduler.c");
    nob_da_append(&sources, "src/engine/app/engine_phases/engine_phase.c");
    nob_da_append(&sources, "src/engine/app/engine_phases/engine_phase_engine_hooks.c");
    nob_da_append(&sources, "src/engine/app/engine_scenes/engine_scenes.c");
    nob_da_append(&sources, "tests/engine/unit/core/engine/engine_stubs.c");
    nob_da_append(&sources, "tests/engine/unit/app/test_engine_app.c");
    nob_da_append(&sources, "tests/engine/unit/app/test_engine_scheduler.c");
    nob_da_append(&sources, "tests/engine/unit/app/test_engine_scenes.c");
    nob_da_append(&sources, "tests/engine/unit/app/test_engine_phase.c");
    nob_da_append(&sources, runner_path);

    Nob_File_Paths objs = {0};
    for (size_t i = 0; i < sources.count; ++i) {
        const char *src = sources.items[i];
        const char *stem = sanitize_path_for_obj(src);
        const char *obj = nob_temp_sprintf("build/tests/obj/app/%s.o", stem);
        nob_da_append(&objs, obj);
        if (!compile_obj(cc, cflags, includes, src, obj)) return 1;
    }

    Nob_Cmd cmd = {0};
    {
        Nob_String_Builder link = {0};
        nob_sb_appendf(&link, "%s -shared ", cc);
        sb_append_paths(&link, &objs);
        if (coverage) nob_sb_append_cstr(&link, "--coverage ");
        nob_sb_append_cstr(&link, "-o build/tests/plugins/tests_app.so -lm");
        nob_sb_append_null(&link);
        nob_cmd_append(&cmd, "sh", "-lc", link.items);
        if (!nob_cmd_run_sync_and_reset(&cmd)) return 1;
        nob_sb_free(link);
    }

    return 0;
}
