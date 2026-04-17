// Build + run the proc_gen_perf benchmark.
// Bootstrap: cc tests/game/stress/build_proc_gen_perf.c -o nob_proc_gen_perf
// Then:      ./nob_proc_gen_perf --run

#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif

#define NOB_IMPLEMENTATION
#include "../../../third_party/nob.h"

#include <string.h>

static const char *PROC_GEN_SOURCES[] = {
    "src/engine/core/logger/logger.c",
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
    "tests/game/stress/proc_gen_perf.c",
};

static bool compile_perf(const char *cc, bool optimized)
{
    Nob_Cmd cmd = {0};
    nob_cmd_append(&cmd, cc, "-std=c99", "-Wall", "-Wextra",
                   optimized ? "-O2" : "-O0",
                   "-D_POSIX_C_SOURCE=200809L",
                   "-I", "src",
                   "-I", "third_party/xml.c/src");
    for (size_t i = 0; i < sizeof(PROC_GEN_SOURCES) / sizeof(PROC_GEN_SOURCES[0]); ++i) {
        nob_cmd_append(&cmd, PROC_GEN_SOURCES[i]);
    }
    nob_cmd_append(&cmd, "-o", "build/tests/game/proc_gen_perf", "-lm");
    return nob_cmd_run_sync_and_reset(&cmd);
}

int main(int argc, char **argv)
{
    NOB_GO_REBUILD_URSELF(argc, argv);

    bool run = false;
    bool no_build = false;
    bool optimized = true;
    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--run") == 0) run = true;
        else if (strcmp(argv[i], "--no-build") == 0) no_build = true;
        else if (strcmp(argv[i], "--debug") == 0) optimized = false;
        else if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
            printf("Usage: %s [--run] [--no-build] [--debug]\n", argv[0]);
            return 0;
        } else {
            fprintf(stderr, "unknown arg: %s\n", argv[i]);
            return 2;
        }
    }

    if (!nob_mkdir_if_not_exists("build")) return 1;
    if (!nob_mkdir_if_not_exists("build/tests")) return 1;
    if (!nob_mkdir_if_not_exists("build/tests/game")) return 1;

    if (!no_build) {
        const char *cc = getenv("CC");
        if (!cc || cc[0] == '\0') cc = "cc";
        if (!compile_perf(cc, optimized)) return 1;
    }

    if (run) {
        Nob_Cmd cmd = {0};
        nob_cmd_append(&cmd, "build/tests/game/proc_gen_perf");
        if (!nob_cmd_run_sync_and_reset(&cmd)) return 1;
    }
    return 0;
}
