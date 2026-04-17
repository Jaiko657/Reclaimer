#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif

#define NOB_IMPLEMENTATION
#include "../../../../../third_party/nob.h"

#include "../../../../framework/unit/runner_gen.c"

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
    if (!nob_mkdir_if_not_exists("build/tests/obj/ecs_core")) return 1;
    if (!nob_mkdir_if_not_exists("build/tests/plugins")) return 1;

    Nob_File_Paths test_sources = {0};
    nob_da_append(&test_sources, "tests/engine/unit/ecs/core/test_ecs_core.c");

    const char *runner_path = "build/tests/gen/tests_ecs_core_runner.c";
    if (!generate_unity_runner("ecs_core", &test_sources, runner_path)) return 1;

    const char *cc = getenv("CC");
    if (!cc || cc[0] == '\0') cc = "cc";

    const char *includes =
        "-I third_party/Unity/src "
        "-I src "
        ""
        "-I tests/engine/unit/ecs/core "
        "-I tests/framework/unit";
    const char *cflags = coverage
        ? "-std=c99 -Wall -Wextra -O0 -g -fPIC --coverage "
        : "-std=c99 -Wall -Wextra -O0 -g -fPIC ";

    Nob_File_Paths sources = {0};
    nob_da_append(&sources, "third_party/Unity/src/unity.c");
    nob_da_append(&sources, "src/engine/core/input/input.c");
    nob_da_append(&sources, "src/engine/core/input/input_engine_actions.c");
    nob_da_append(&sources, "src/game/game_actions.c");
    nob_da_append(&sources, "src/backends/headless/input.c");
    nob_da_append(&sources, "src/backends/headless/input_tables.c");
    nob_da_append(&sources, "src/backends/headless/time.c");
    nob_da_append(&sources, "src/engine/utils/bump_alloc.c");
    nob_da_append(&sources, "src/engine/ecs/ecs_physics_tags.c");
    nob_da_append(&sources, "src/engine/ecs/core/ecs_registry.c");
    nob_da_append(&sources, "src/engine/ecs/core/ecs_engine_components.c");
    nob_da_append(&sources, "src/engine/ecs/core/ecs_core.c");
    nob_da_append(&sources, "src/engine/ecs/ecs_engine.c");
    nob_da_append(&sources, "src/engine/ecs/components/ecs_component_phys_body.c");
    nob_da_append(&sources, "src/engine/ecs/components/ecs_component_pos.c");
    nob_da_append(&sources, "src/engine/ecs/components/ecs_component_vel.c");
    nob_da_append(&sources, "src/engine/ecs/components/ecs_component_col.c");
    nob_da_append(&sources, "src/engine/ecs/components/ecs_component_trigger.c");
    nob_da_append(&sources, "src/engine/ecs/components/ecs_component_billboard.c");
    nob_da_append(&sources, "src/engine/ecs/components/ecs_component_name.c");
    nob_da_append(&sources, "src/engine/ecs/components/ecs_component_spr.c");
    nob_da_append(&sources, "src/engine/ecs/components/ecs_component_anim.c");
    nob_da_append(&sources, "src/engine/ecs/systems/ecs_physics.c");
    nob_da_append(&sources, "src/engine/ecs/systems/ecs_anim.c");
    nob_da_append(&sources, "src/engine/ecs/systems/ecs_effects.c");
    nob_da_append(&sources, "src/game/ecs/ecs_game.c");
    nob_da_append(&sources, "src/game/ecs/components/ecs_component_ai_role.c");
    nob_da_append(&sources, "src/game/ecs/components/ecs_component_conveyor.c");
    nob_da_append(&sources, "src/game/ecs/components/ecs_component_conveyor_rider.c");
    nob_da_append(&sources, "src/game/ecs/components/ecs_component_liftable.c");
    nob_da_append(&sources, "src/game/ecs/components/ecs_component_grav_gun.c");
    nob_da_append(&sources, "src/game/ecs/components/ecs_component_gun_charger.c");
    nob_da_append(&sources, "src/game/ecs/components/ecs_component_noise_maker.c");
    nob_da_append(&sources, "src/game/ecs/components/ecs_component_nav_intent.c");
    nob_da_append(&sources, "src/game/ecs/components/ecs_component_nav_plan.c");
    nob_da_append(&sources, "src/game/ecs/components/ecs_component_unpacker.c");
    nob_da_append(&sources, "src/game/ecs/components/ecs_component_unloader.c");
    nob_da_append(&sources, "src/game/ecs/components/ecs_component_resource.c");
    nob_da_append(&sources, "src/game/ecs/components/ecs_component_storage.c");
    nob_da_append(&sources, "src/game/ecs/components/ecs_component_recycle_bin.c");
    nob_da_append(&sources, "src/game/ecs/components/ecs_component_item.c");
    nob_da_append(&sources, "src/game/ecs/components/ecs_component_repairable_objective.c");
    nob_da_append(&sources, "src/game/ecs/helpers/ecs_resource_helpers.c");
    nob_da_append(&sources, "src/game/ecs/helpers/ecs_storage_helpers.c");
    nob_da_append(&sources, "src/game/ecs/helpers/ecs_item_helpers.c");
    nob_da_append(&sources, "src/game/ecs/systems/ecs_storage.c");
    nob_da_append(&sources, "src/game/ecs/systems/ecs_unloader.c");
    nob_da_append(&sources, "src/game/ecs/systems/ecs_recycler.c");
    nob_da_append(&sources, "src/engine/ecs/systems/ecs_proximity.c");
    nob_da_append(&sources, "src/engine/ecs/systems/ecs_billboards.c");
    nob_da_append(&sources, "src/game/ecs/ecs_billboards_filter.c");
    nob_da_append(&sources, "src/game/ecs/systems/ecs_gravity_gun.c");
    nob_da_append(&sources, "src/game/ecs/components/ecs_component_doors.c");
    nob_da_append(&sources, "src/game/ecs/systems/ecs_door_systems.c");
    nob_da_append(&sources, "src/game/ecs/systems/ecs_conveyor.c");
    nob_da_append(&sources, "src/game/ecs/systems/ecs_anim_controller.c");
    nob_da_append(&sources, "src/game/services/navigation/location_point.c");
    nob_da_append(&sources, "tests/engine/unit/ecs/core/ecs_core_stubs.c");
    nob_da_append(&sources, "tests/engine/unit/ecs/core/test_ecs_core.c");
    nob_da_append(&sources, runner_path);

    Nob_File_Paths objs = {0};
    for (size_t i = 0; i < sources.count; ++i) {
        const char *src = sources.items[i];
        const char *stem = sanitize_path_for_obj(src);
        const char *obj = nob_temp_sprintf("build/tests/obj/ecs_core/%s.o", stem);
        nob_da_append(&objs, obj);
        if (!compile_obj(cc, cflags, includes, src, obj)) return 1;
    }

    Nob_Cmd cmd = {0};
    {
        Nob_String_Builder link = {0};
        nob_sb_appendf(&link, "%s -shared ", cc);
        sb_append_paths(&link, &objs);
        if (coverage) nob_sb_append_cstr(&link, "--coverage ");
        nob_sb_append_cstr(&link, "-o build/tests/plugins/tests_ecs_core.so -lm");
        nob_sb_append_null(&link);
        nob_cmd_append(&cmd, "sh", "-lc", link.items);
        if (!nob_cmd_run_sync_and_reset(&cmd)) return 1;
        nob_sb_free(link);
    }

    return 0;
}
