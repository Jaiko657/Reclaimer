#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif

#define NOB_IMPLEMENTATION
#include "../../../../third_party/nob.h"

#include "../../../framework/unit/runner_gen.c"
#include "build_backend_common.c"

int main(int argc, char **argv)
{
    NOB_GO_REBUILD_URSELF(argc, argv);

    bool coverage = false;
    const char *cc = NULL;
    if (!common_setup(argc, argv, &coverage, &cc)) return 1;

    Nob_File_Paths tests = {0};
    Nob_File_Paths srcs = {0};
    nob_da_append(&tests, "tests/engine/unit/backends/headless/test_headless_backends.c");
    nob_da_append(&srcs, "third_party/Unity/src/unity.c");
    nob_da_append(&srcs, "src/backends/headless/input.c");
    nob_da_append(&srcs, "src/backends/headless/platform.c");
    nob_da_append(&srcs, "src/backends/headless/time.c");
    nob_da_append(&srcs, "src/backends/headless/backend_init.c");
    nob_da_append(&srcs, "src/engine/core/logger/logger.c");
    nob_da_append(&srcs, "tests/engine/unit/backends/headless/test_headless_backends.c");

    return build_suite(cc, coverage, "headless_backends", "headless_backends",
                       "-I third_party/Unity/src -I src -I tests/framework/unit",
                       &tests, &srcs) ? 0 : 1;
}
