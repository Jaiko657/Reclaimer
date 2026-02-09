#include "game/debug/debug_commands/debug_command_game_register_all.h"

#if DEBUG_BUILD

void debug_command_register_free_cam(void);
void debug_command_register_door_lock(void);

void debug_command_game_register_all(void)
{
    debug_command_register_free_cam();
    debug_command_register_door_lock();
}

#endif
