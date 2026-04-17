#include "game/ui/ui.h"
#include "engine/renderer/renderer.h"
#include "game/awareness_indicator/awareness_indicator.h"

#include <stddef.h>

void game_ui_layer_hud(const render_view_t* view, void* data);
void game_ui_layer_grav_gun(const render_view_t* view, void* data);
void game_ui_layer_game_over(const render_view_t* view, void* data);
void game_ui_layer_level_transition(const render_view_t* view, void* data);
void game_ui_layer_resources(const render_view_t* view, void* data);
void game_ui_layer_inventory(const render_view_t* view, void* data);

void ui_layers_game_register_all(void)
{
    renderer_ui_register_layer(game_ui_layer_hud, NULL, 0);
    renderer_ui_register_layer(game_ui_layer_resources, NULL, 5);
    renderer_ui_register_layer(game_ui_layer_grav_gun, NULL, 10);
    awareness_indicator_register_ui_layer();
    renderer_ui_register_layer(game_ui_layer_inventory, NULL, 500);
    renderer_ui_register_layer(game_ui_layer_level_transition, NULL, 900);
    renderer_ui_register_layer(game_ui_layer_game_over, NULL, 1000);
}
