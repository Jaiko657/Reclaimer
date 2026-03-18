#include "game/ecs/ecs_game.h"
#if DEBUG_BUILD
static bool g_ai_debug_log;
static bool g_direction_test_log;
void ai_debug_set_logging(bool v) { g_ai_debug_log = v; }
bool ai_debug_get_logging(void)   { return g_ai_debug_log; }
void direction_test_set_logging(bool v) { g_direction_test_log = v; }
bool direction_test_get_logging(void)   { return g_direction_test_log; }
#endif

