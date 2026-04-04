#pragma once

#include <stddef.h>

const char* engine_debug_args_find_work_dir_override(int argc, char** argv,
                                                     char* out_buf, size_t out_buf_size);

#if DEBUG_BUILD
void engine_debug_args_init(int argc, char** argv);
const char* engine_debug_args_seed_override(void);
#endif
