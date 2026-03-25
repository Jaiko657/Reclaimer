#pragma once

#include <stdbool.h>

typedef enum {
    GAME_MANAGER_STATE_PLAYING = 0,
    GAME_MANAGER_STATE_GAME_OVER,
} game_manager_state_t;

typedef enum {
    REASON_NONE = 0,
    REASON_ACID_ROOM,
    REASON_MECH_SHOCK,
} game_over_reason_t;

typedef struct {
    float overlay_alpha;
    float title_alpha;
    float red_pulse;
    const char* subtitle;
    bool show_retry_prompt;
    float retry_prompt_alpha;
} game_over_view_t;

void game_manager_init(void);
void game_manager_shutdown(void);
const char* game_manager_startup_tmx_path(void);
void game_manager_game_over(game_over_reason_t reason);
bool game_manager_retry_from_game_over(void);
void game_manager_reset_to_playing(void);

game_manager_state_t game_manager_state(void);
bool game_manager_is_game_over(void);
bool game_manager_should_hide_hud(void);
bool game_manager_should_block_input(void);
game_over_view_t game_manager_game_over_view(void);

#if DEBUG_BUILD
void debug_command_register_game_manager(void);
#else
static inline void debug_command_register_game_manager(void) {}
#endif
