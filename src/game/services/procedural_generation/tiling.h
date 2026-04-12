#ifndef TILING_H
#define TILING_H

#include "dungeon.h"
#include "areas.h"

// Build finished tiled background + walls layers on the dungeon
// areas may be NULL; acid_danger and reward_deadend require a valid areas pointer.
void build_tiled_layers(Dungeon *d,
                        bool show_room_vertical_walls,
                        bool show_room_side_walls,
                        bool show_doors,
                        bool fix_corners,
                        bool add_acid_danger_rooms,
                        bool add_reward_deadend,
                        const Areas *areas);

#endif // TILING_H

