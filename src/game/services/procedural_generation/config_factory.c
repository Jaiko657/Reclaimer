#include "config_factory.h"

static int clamp_int(int value, int min_value, int max_value) {
    if (value < min_value) return min_value;
    if (value > max_value) return max_value;
    return value;
}

int config_factory_clamp_level(int level) {
    return clamp_int(level,
                     CONFIG_FACTORY_DEFAULT_MIN_LEVEL,
                     CONFIG_FACTORY_DEFAULT_MAX_LEVEL);
}

DungeonConfig config_factory_base_config(void) {
    DungeonConfig cfg = {
        .width = 24,
        .height = 18,
        .room_count = 40,
        .room_min_w = 4,
        .room_max_w = 8,
        .room_min_h = 3,
        .room_max_h = 5,
        .extra_edge_prob = 0.3,

        .room_penalty = 2,
        .empty_penalty = 5,
        .hall_penalty = 1,
        .near_room_penalty = 12,
        .turn_outside_penalty = 10,
        .turn_inside_penalty = 0,
        .corner_penalty = 50,
        .adjacent_to_corner_penalty = 30,

        .widen_doors = true,
        .join_rooms = true,
        .expand_rooms = true,
        .fix_two_tall_gaps = true,
        .fix_one_tile_teeth = true,
        .place_doors = true,
        .place_struts = true,
        .place_decorations = true,
        .place_items = true,

        .show_room_vertical_walls = true,
        .show_room_side_walls = true,
        .fix_corners = true,

        .add_doors = true,
        .add_door_trim = true,
        .add_acid_danger_rooms = true,
        .add_reward_deadend = true,
        .add_extraction_portal = true,

        .place_game_entities = true,
        .max_thieves = 0,
        .max_drones = 1,
        .drone_min_tile_distance = 8,
        .max_objectives = 1,

        .seed_fix_post_generation = true,
        .seed_fix_post_structural = true,
        .seed_fix_post_placement = true,
        .seed_fix_max_seconds = 0.0,
        .seed_fix_max_attempts = 700,

        .seed = 0,
    };
    return cfg;
}

DungeonConfig config_factory_config_for_level(int level) {
    int clamped_level = config_factory_clamp_level(level);
    DungeonConfig cfg = config_factory_base_config();

    // height_growth_early: levels 1-10, after=hold.
    if (clamped_level >= 1) {
        int effective_level = clamp_int(clamped_level, 1, 10);
        cfg.height += (effective_level - 1) * 1;
    }

    // width_growth_mid_late: levels 10-18, after=hold.
    if (clamped_level >= 10) {
        int effective_level = clamp_int(clamped_level, 10, 18);
        cfg.width += (effective_level - 10) * 1;
    }

    // height_growth_finale: levels 18-20, after=hold.
    if (clamped_level >= 18) {
        int effective_level = clamp_int(clamped_level, 18, 20);
        cfg.height += (effective_level - 18) * 1;
    }

    // intro_no_thieves: levels 1-3, after=stop.
    if (clamped_level >= 1 && clamped_level <= 3) {
        cfg.max_thieves = 0;
    }

    // intro_limited_drones: levels 1-6, after=stop.
    if (clamped_level >= 1 && clamped_level <= 6) {
        cfg.max_drones = 1;
    }

    // objective_ramp: levels 1-5 stay at 1; ramp 1->5 across levels 5-20.
    if (clamped_level >= 5) {
        int effective_level = clamp_int(clamped_level, 5, 20);
        int value = 1 + ((effective_level - 5) * 4) / 15;
        cfg.max_objectives = clamp_int(value, 1, 5);
    }

    // unlock_thieves: levels 4-10, after=hold.
    if (clamped_level >= 4) {
        int effective_level = clamp_int(clamped_level, 4, 10);
        int value = 1 + ((effective_level - 4) * 1);
        cfg.max_thieves = clamp_int(value, 0, 4);
    }

    // more_rooms_late: levels 8-20, after=hold.
    if (clamped_level >= 8) {
        int effective_level = clamp_int(clamped_level, 8, 20);
        int value = cfg.room_count + ((effective_level - 8) * 2);
        cfg.room_count = clamp_int(value, 0, 70);
    }

    cfg.seed = 0;
    return cfg;
}
