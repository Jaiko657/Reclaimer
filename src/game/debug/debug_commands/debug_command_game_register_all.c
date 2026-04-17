#include "game/debug/debug_commands/debug_command_game_register_all.h"

#if DEBUG_BUILD

void debug_command_register_free_cam(void);
void debug_command_register_door_lock(void);
void debug_command_register_door_lock_toggle_tool(void);
void debug_command_register_drop_effect_tool(void);
void debug_command_register_nav_plan(void);
void debug_command_register_ai_task(void);
void debug_command_register_ai_hearing(void);
void debug_command_register_ai_sight(void);
void debug_command_register_facts_overlay(void);
void debug_command_register_door_state_overlay(void);
void debug_command_register_grav_gun(void);
void debug_command_register_emp(void);
void debug_command_register_upgrade_station(void);
void debug_command_register_run_test(void);
void debug_command_register_awareness_indicator(void);
void debug_command_register_game_manager(void);
void debug_command_register_level_manager(void);
void debug_command_register_extraction_status(void);
void debug_command_register_proc_gen(void);

void debug_command_game_register_all(void)
{
    debug_command_register_free_cam();
    debug_command_register_door_lock_toggle_tool();
    debug_command_register_drop_effect_tool();
    debug_command_register_door_lock();
    debug_command_register_nav_plan();
    debug_command_register_ai_task();
    debug_command_register_ai_hearing();
    debug_command_register_ai_sight();
    debug_command_register_facts_overlay();
    debug_command_register_door_state_overlay();
    debug_command_register_grav_gun();
    debug_command_register_emp();
    debug_command_register_upgrade_station();
    debug_command_register_run_test();
    debug_command_register_awareness_indicator();
    debug_command_register_game_manager();
    debug_command_register_level_manager();
    debug_command_register_extraction_status();
    debug_command_register_proc_gen();
}

#endif
