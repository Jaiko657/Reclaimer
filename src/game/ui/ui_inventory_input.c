#include "game/ui/ui_inventory_input.h"
#include "game/game_actions.h"

#include <stddef.h>

static bool g_inventory_visible = false;

void sys_inventory_input_adapt(float dt, const input_t* in)
{
    (void)dt;
    g_inventory_visible = (in != NULL) && input_down(in, ACT_INVENTORY);
}

bool ui_inventory_is_visible(void)
{
    return g_inventory_visible;
}
