#pragma once

/* Re-link an already-held gun to the player if the handle was dropped
 * across a scene transition. Does not auto-pickup an unheld gun. */
void grav_gun_equip_player_if_needed(void);

/* Force the player to pick up the first unheld grav gun in the world.
 * Used on hub→level transition so a floor-gun left behind gets carried
 * along instead of being destroyed by the scene swap. No-op if the
 * player already holds one or no unheld gun exists. */
void grav_gun_force_equip_unheld_to_player(void);
