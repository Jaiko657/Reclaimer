// Player placement. Finds the room flagged as "start" (fallback: room 0),
// picks a central floor tile, and emits the player entity

#include "internal.h"

#include <stdio.h>

void place_emit_player(const PlaceCtx *ctx, PlacementRng *rng, Placement *out) {
    int start_room_id = -1;
    if (ctx->areas->room_meta) {
        for (int i = 0; i < ctx->areas->room_meta_count; ++i) {
            if (ctx->areas->room_meta[i].area_type == AREA_TYPE_START) {
                start_room_id = i; break;
            }
        }
    }
    if (start_room_id < 0) start_room_id = 0;

    PlaceTile spot;
    if (!place_pick_floor_tile_in_room(start_room_id, ctx, rng, NULL, 0, 0, &spot)) return;

    PlacedEntity *e = placement_push_entity(out);
    if (!e) return;
    snprintf(e->name, sizeof(e->name), "player");
    snprintf(e->prefab, sizeof(e->prefab), "%s", PREFAB_PLAYER);
    e->x = spot.x * 32.0 + 8.0;
    e->y = spot.y * 32.0 + 12.0;
    e->w = 16;
    e->h = 16;
    out->player_placed = true;
}
