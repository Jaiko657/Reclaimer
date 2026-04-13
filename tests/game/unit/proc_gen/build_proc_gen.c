#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif

#define NOB_IMPLEMENTATION
#include "../../../../third_party/nob.h"

#include "../../../framework/unit/runner_gen.c"

#include <string.h>

static const char *PROC_GEN_SOURCES[] = {
    "src/game/services/procedural_generation/areas.c",
    "src/game/services/procedural_generation/config_factory.c",
    "src/game/services/procedural_generation/dungeon.c",
    "src/game/services/procedural_generation/pipeline.c",
    "src/game/services/procedural_generation/proc_gen_debug.c",
    "src/game/services/procedural_generation/tiling.c",
    "src/game/services/procedural_generation/lib/rng.c",
    "src/game/services/procedural_generation/phases/01_generation/corner_repair.c",
    "src/game/services/procedural_generation/phases/01_generation/corridors.c",
    "src/game/services/procedural_generation/phases/01_generation/generator.c",
    "src/game/services/procedural_generation/phases/01_generation/graph.c",
    "src/game/services/procedural_generation/phases/01_generation/grid.c",
    "src/game/services/procedural_generation/phases/01_generation/rooms.c",
    "src/game/services/procedural_generation/phases/01_generation/seed_fix.c",
    "src/game/services/procedural_generation/phases/01_generation/triangulation.c",
    "src/game/services/procedural_generation/phases/01_generation/validation.c",
    "src/game/services/procedural_generation/phases/02_structural/expand_rooms.c",
    "src/game/services/procedural_generation/phases/02_structural/fix_two_tall_gaps.c",
    "src/game/services/procedural_generation/phases/02_structural/join_rooms.c",
    "src/game/services/procedural_generation/phases/02_structural/remove_one_tile_teeth.c",
    "src/game/services/procedural_generation/phases/02_structural/widen_doors.c",
    "src/game/services/procedural_generation/phases/03_areas/flood.c",
    "src/game/services/procedural_generation/phases/03_areas/metadata.c",
    "src/game/services/procedural_generation/phases/03_areas/rectangles.c",
    "src/game/services/procedural_generation/phases/04_tiled/decorations.c",
    "src/game/services/procedural_generation/phases/04_tiled/doors.c",
    "src/game/services/procedural_generation/phases/04_tiled/rules.c",
    "src/game/services/procedural_generation/phases/05_entities/common.c",
    "src/game/services/procedural_generation/phases/05_entities/context.c",
    "src/game/services/procedural_generation/phases/05_entities/drones.c",
    "src/game/services/procedural_generation/phases/05_entities/heat_exchangers.c",
    "src/game/services/procedural_generation/phases/05_entities/mech.c",
    "src/game/services/procedural_generation/phases/05_entities/placement.c",
    "src/game/services/procedural_generation/phases/05_entities/player.c",
    "src/game/services/procedural_generation/phases/05_entities/rng.c",
    "src/game/services/procedural_generation/phases/05_entities/security.c",
    "src/game/services/procedural_generation/phases/05_entities/thieves.c",
    "src/game/services/procedural_generation/phases/06_export/door_trim.c",
    "src/game/services/procedural_generation/phases/06_export/entities.c",
    "src/game/services/procedural_generation/phases/06_export/extraction_portal.c",
    "src/game/services/procedural_generation/phases/06_export/gids.c",
    "src/game/services/procedural_generation/phases/06_export/objects.c",
    "src/game/services/procedural_generation/phases/06_export/tmx.c",
    "src/game/services/procedural_generation/phases/07_struts/struts.c",
    "src/game/services/procedural_generation/phases/08_decorations/bins.c",
    "src/game/services/procedural_generation/phases/08_decorations/boxes.c",
    "src/game/services/procedural_generation/phases/08_decorations/computers.c",
    "src/game/services/procedural_generation/phases/08_decorations/decorations.c",
    "src/game/services/procedural_generation/phases/08_decorations/screens.c",
    "src/game/services/procedural_generation/phases/08_decorations/state.c",
    "src/game/services/procedural_generation/phases/08_decorations/teaching.c",
    "src/game/services/procedural_generation/phases/09_items/items.c",
};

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
    if (!nob_mkdir_if_not_exists("build/tests/obj/proc_gen")) return 1;
    if (!nob_mkdir_if_not_exists("build/tests/plugins")) return 1;

    Nob_File_Paths test_sources = {0};
    nob_da_append(&test_sources, "tests/game/unit/proc_gen/test_proc_gen.c");

    const char *runner_path = "build/tests/gen/tests_proc_gen_runner.c";
    if (!generate_unity_runner("proc_gen", &test_sources, runner_path)) return 1;

    const char *cc = getenv("CC");
    if (!cc || cc[0] == '\0') cc = "cc";

    const char *includes =
        "-I third_party/Unity/src "
        "-I src "
        "-I tests/game/unit/proc_gen "
        "-I tests/framework/unit";
    const char *cflags = coverage
        ? "-std=c99 -Wall -Wextra -O0 -g -fPIC --coverage -DDEBUG_BUILD=0 "
        : "-std=c99 -Wall -Wextra -O0 -g -fPIC -DDEBUG_BUILD=0 ";

    Nob_File_Paths sources = {0};
    nob_da_append(&sources, "third_party/Unity/src/unity.c");
    nob_da_append(&sources, "src/engine/core/logger/logger.c");
    for (size_t i = 0; i < sizeof(PROC_GEN_SOURCES) / sizeof(PROC_GEN_SOURCES[0]); ++i) {
        nob_da_append(&sources, PROC_GEN_SOURCES[i]);
    }
    nob_da_append(&sources, "tests/game/unit/proc_gen/test_proc_gen.c");
    nob_da_append(&sources, runner_path);

    Nob_File_Paths objs = {0};
    for (size_t i = 0; i < sources.count; ++i) {
        const char *src = sources.items[i];
        const char *stem = sanitize_path_for_obj(src);
        const char *obj = nob_temp_sprintf("build/tests/obj/proc_gen/%s.o", stem);
        nob_da_append(&objs, obj);
        if (!compile_obj(cc, cflags, includes, src, obj)) return 1;
    }

    Nob_Cmd cmd = {0};
    {
        Nob_String_Builder link = {0};
        nob_sb_appendf(&link, "%s -shared ", cc);
        sb_append_paths(&link, &objs);
        if (coverage) nob_sb_append_cstr(&link, "--coverage ");
        nob_sb_append_cstr(&link, "-o build/tests/plugins/tests_proc_gen.so -lm");
        nob_sb_append_null(&link);
        nob_cmd_append(&cmd, "sh", "-lc", link.items);
        if (!nob_cmd_run_sync_and_reset(&cmd)) return 1;
        nob_sb_free(link);
    }

    return 0;
}
