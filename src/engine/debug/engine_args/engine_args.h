#pragma once

#if DEBUG_BUILD
void engine_args_init(int argc, char** argv);
#else
static inline void engine_args_init(int argc, char** argv) { (void)argc; (void)argv; }
#endif
