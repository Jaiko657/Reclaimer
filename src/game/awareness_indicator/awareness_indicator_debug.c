#include "game/awareness_indicator/awareness_indicator.h"

#if DEBUG_BUILD

static bool g_awareness_debug_show_rail;

void awareness_indicator_debug_show_rail_set(bool on)
{
    g_awareness_debug_show_rail = on;
}

bool awareness_indicator_debug_show_rail_get(void)
{
    return g_awareness_debug_show_rail;
}

#endif

