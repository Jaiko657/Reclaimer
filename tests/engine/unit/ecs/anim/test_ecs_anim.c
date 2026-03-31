#include "unity.h"

#include "engine/ecs/ecs.h"
#include "game/ecs/ecs_game.h"
#include "engine/utils/bump_alloc.h"
#include "engine/core/input/input.h"

#include <string.h>

void ecs_anim_stub_set_player(ecs_entity_t e);
void sys_anim_controller_adapt(float dt, const input_t* in);
void sys_anim_sprite_adapt(float dt, const input_t* in);
void ecs_anim_reset_allocator(void);
void ecs_anim_shutdown_allocator(void);

static void set_player_anim_names(ecs_entity_t e)
{
    static const char names[MAX_ANIMS][ANIM_NAME_MAX] = {
        "walk_n", "walk_ne", "walk_e", "walk_se", "walk_s", "walk_sw", "walk_w", "walk_nw",
        "idle_n", "idle_ne", "idle_e", "idle_se", "idle_s", "idle_sw", "idle_w", "idle_nw"
    };
    ecs_anim_set_names(e, MAX_ANIMS, names);
}

static void add_anim_default_named(
    ecs_entity_t e,
    int frame_w,
    int frame_h,
    int anim_count,
    const int* frames_per_anim,
    const anim_frame_coord_t* frames,
    int frame_buffer_width,
    float fps)
{
    bool loops[MAX_ANIMS] = {0};
    char names[MAX_ANIMS][ANIM_NAME_MAX] = {{0}};
    int use_anims = anim_count;
    if (use_anims < 0) use_anims = 0;
    if (use_anims > MAX_ANIMS) use_anims = MAX_ANIMS;
    for (int i = 0; i < use_anims; ++i) loops[i] = true;
    cmp_add_anim(e, frame_w, frame_h, anim_count, frames_per_anim, loops,
                 frames, frame_buffer_width, fps, names);
}

void setUp(void)
{
    CMP_POS = 0;
    CMP_VEL = 1;
    CMP_SPR = 2;
    CMP_ANIM = 3;
    CMP_COL = 4;
    CMP_TRIGGER = 5;
    CMP_BILLBOARD = 6;
    CMP_NAME = 7;
    CMP_PHYS_BODY = 8;
    CMP_ROLE = 9;
    CMP_GRAV_GUN = 10;
    CMP_ROLE = 11;
    CMP_AI_TASK = 12;
    CMP_MOVEMENT_ALARM = 13;

    memset(ecs_mask, 0, sizeof(ecs_mask));
    memset(ecs_gen, 0, sizeof(ecs_gen));
    memset(cmp_anim, 0, sizeof(cmp_anim));
    memset(cmp_vel, 0, sizeof(cmp_vel));
    memset(cmp_spr, 0, sizeof(cmp_spr));
    memset(cmp_role, 0, sizeof(cmp_role));
    memset(cmp_movement_alarm, 0, sizeof(cmp_movement_alarm));
    ecs_anim_reset_allocator();
}

void tearDown(void)
{
    ecs_anim_shutdown_allocator();
}

void test_cmp_add_anim_sets_fields_and_mask(void)
{
    ecs_gen[0] = 1;
    ecs_entity_t e = {0, 1};

    int frames_per_anim[1] = {2};
    const int frame_buffer_width = 2;
    anim_frame_coord_t frames[2] = {
        [0] = (anim_frame_coord_t){ .col = 1, .row = 2 },
        [1] = (anim_frame_coord_t){ .col = 3, .row = 4 },
    };

    add_anim_default_named(e, 16, 8, 1, frames_per_anim, frames, frame_buffer_width, 4.0f);

    TEST_ASSERT_TRUE(ecs_mask[0] & CMP_MASK(CMP_ANIM));
    TEST_ASSERT_EQUAL_INT(16, cmp_anim[0].frame_w);
    TEST_ASSERT_EQUAL_INT(8, cmp_anim[0].frame_h);
    TEST_ASSERT_EQUAL_INT(1, cmp_anim[0].anim_count);
    TEST_ASSERT_EQUAL_INT(0, cmp_anim[0].current_anim);
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.25f, cmp_anim[0].frame_duration);
}

void test_cmp_add_anim_defaults_fps_when_non_positive(void)
{
    ecs_gen[0] = 1;
    ecs_entity_t e = {0, 1};

    int frames_per_anim[1] = {1};
    const int frame_buffer_width = 1;
    anim_frame_coord_t frames[1] = {
        [0] = (anim_frame_coord_t){ .col = 0, .row = 0 },
    };

    add_anim_default_named(e, 8, 8, 1, frames_per_anim, frames, frame_buffer_width, 0.0f);

    TEST_ASSERT_FLOAT_WITHIN(0.0001f, 0.1f, cmp_anim[0].frame_duration);
}

void test_sys_anim_controller_sets_idle_and_walk_anim(void)
{
    ecs_gen[0] = 1;
    ecs_entity_t player = {0, 1};
    ecs_anim_stub_set_player(player);

    int frames_per_anim[MAX_ANIMS];
    anim_frame_coord_t frames[MAX_ANIMS];
    for (int i = 0; i < MAX_ANIMS; ++i) {
        frames_per_anim[i] = 1;
        frames[i] = (anim_frame_coord_t){ .col = i, .row = 0 };
    }

    const int frame_buffer_width = 1;
    add_anim_default_named(player, 16, 16, MAX_ANIMS, frames_per_anim, frames, frame_buffer_width, 4.0f);
    set_player_anim_names(player);
    ecs_mask[0] |= CMP_MASK(CMP_VEL);
    cmp_vel[0].facing.facingDir = DIR_EAST;
    cmp_vel[0].x = 0.0f;
    cmp_vel[0].y = 0.0f;

    sys_anim_controller_adapt(0.0f, NULL);
    TEST_ASSERT_EQUAL_INT(8 + DIR_EAST, cmp_anim[0].current_anim);

    cmp_vel[0].x = 1.0f;
    sys_anim_controller_adapt(0.0f, NULL);
    TEST_ASSERT_EQUAL_INT(DIR_EAST, cmp_anim[0].current_anim);
}

void test_sys_anim_controller_uses_grav_gun_anim_names_for_player_holding_state(void)
{
    ecs_gen[0] = 1;
    ecs_entity_t player = {0, 1};
    ecs_anim_stub_set_player(player);

    int frames_per_anim[MAX_ANIMS];
    anim_frame_coord_t frames[MAX_ANIMS];
    for (int i = 0; i < MAX_ANIMS; ++i) {
        frames_per_anim[i] = 1;
        frames[i] = (anim_frame_coord_t){ .col = i, .row = 0 };
    }

    const int frame_buffer_width = 1;
    add_anim_default_named(player, 16, 16, MAX_ANIMS, frames_per_anim, frames, frame_buffer_width, 4.0f);
    set_player_anim_names(player);
    ecs_mask[0] |= CMP_MASK(CMP_VEL);
    cmp_vel[0].facing.facingDir = DIR_EAST;
    cmp_vel[0].x = 0.0f;
    cmp_vel[0].y = 0.0f;
    cmp_role[0].role = ROLE_PLAYER;
    cmp_role[0].transient.player.currently_holding = PLAYER_HOLDING_GRAV_GUN;

    char names[MAX_ANIMS][ANIM_NAME_MAX] = {0};
    for (int n = 0; n < MAX_ANIMS; ++n) {
        strncpy(names[n], cmp_anim[0].anim_names[n], ANIM_NAME_MAX - 1);
        names[n][ANIM_NAME_MAX - 1] = '\0';
    }
    strncpy(names[10], "grav_gun_idle_e", ANIM_NAME_MAX - 1);
    names[10][ANIM_NAME_MAX - 1] = '\0';
    strncpy(names[2], "grav_gun_walk_e", ANIM_NAME_MAX - 1);
    names[2][ANIM_NAME_MAX - 1] = '\0';
    ecs_anim_set_names(player, MAX_ANIMS, names);

    sys_anim_controller_adapt(0.0f, NULL);
    TEST_ASSERT_EQUAL_INT(10, cmp_anim[0].current_anim);

    cmp_vel[0].x = 1.0f;
    sys_anim_controller_adapt(0.0f, NULL);
    TEST_ASSERT_EQUAL_INT(2, cmp_anim[0].current_anim);
}

void test_sys_anim_controller_ignores_invalid_facing(void)
{
    ecs_gen[0] = 1;
    ecs_entity_t player = {0, 1};
    ecs_anim_stub_set_player(player);

    int frames_per_anim[1] = {1};
    const int frame_buffer_width = 1;
    anim_frame_coord_t frames[1] = {
        [0] = (anim_frame_coord_t){ .col = 0, .row = 0 },
    };

    add_anim_default_named(player, 8, 8, 1, frames_per_anim, frames, frame_buffer_width, 4.0f);
    ecs_anim_set_names(player, 1, (const char [1][ANIM_NAME_MAX]){ "walk_n" });
    ecs_mask[0] |= CMP_MASK(CMP_VEL);
    cmp_vel[0].facing.facingDir = (facing_t)30;
    cmp_anim[0].current_anim = 0;

    sys_anim_controller_adapt(0.0f, NULL);
    TEST_ASSERT_EQUAL_INT(0, cmp_anim[0].current_anim);
}

void test_sys_anim_controller_skips_alive_entities_missing_required_components(void)
{
    ecs_gen[0] = 1;
    ecs_mask[0] = CMP_MASK(CMP_VEL);
    cmp_vel[0].x = 3.0f;
    cmp_vel[0].facing.facingDir = DIR_EAST;

    sys_anim_controller_adapt(0.0f, NULL);

    TEST_ASSERT_EQUAL_INT(0, cmp_anim[0].current_anim);

    memset(cmp_vel, 0, sizeof(cmp_vel));
    memset(cmp_anim, 0, sizeof(cmp_anim));
    ecs_mask[0] = CMP_MASK(CMP_ANIM);
    cmp_anim[0].current_anim = 4;

    sys_anim_controller_adapt(0.0f, NULL);

    TEST_ASSERT_EQUAL_INT(4, cmp_anim[0].current_anim);
}

void test_sys_anim_controller_sets_drone_hover_blue_and_red_variants(void)
{
    ecs_gen[0] = 1;
    ecs_entity_t drone = {0, 1};

    int frames_per_anim[4] = {1, 1, 1, 1};
    anim_frame_coord_t frames[4] = {
        { .col = 0, .row = 0 },
        { .col = 1, .row = 0 },
        { .col = 2, .row = 0 },
        { .col = 3, .row = 0 },
    };

    add_anim_default_named(drone, 16, 16, 4, frames_per_anim, frames, 1, 4.0f);
    ecs_anim_set_names(drone, 4, (const char [4][ANIM_NAME_MAX]){
        "hover_blue_e", "hover_red_e", "hover_blue_n", "hover_red_n"
    });
    ecs_mask[0] |= CMP_MASK(CMP_VEL) | CMP_MASK(CMP_ROLE) | CMP_MASK(CMP_AI_TASK);
    cmp_role[0].role = ROLE_DRONE;
    cmp_ai_task[0].type = AI_TASK_PATROL;
    cmp_vel[0].facing.facingDir = DIR_EAST;
    cmp_vel[0].x = 99.0f;
    cmp_vel[0].y = 0.0f;

    sys_anim_controller_adapt(0.0f, NULL);
    TEST_ASSERT_EQUAL_INT(0, cmp_anim[0].current_anim);

    cmp_ai_task[0].type = AI_TASK_DRONE_SPOT;
    sys_anim_controller_adapt(0.0f, NULL);
    TEST_ASSERT_EQUAL_INT(1, cmp_anim[0].current_anim);

    cmp_ai_task[0].type = AI_TASK_DRONE_WAIT;
    sys_anim_controller_adapt(0.0f, NULL);
    TEST_ASSERT_EQUAL_INT(1, cmp_anim[0].current_anim);

    cmp_ai_task[0].type = AI_TASK_DRONE_RETURN;
    sys_anim_controller_adapt(0.0f, NULL);
    TEST_ASSERT_EQUAL_INT(0, cmp_anim[0].current_anim);

    cmp_ai_task[0].type = AI_TASK_PATROL;
    cmp_vel[0].facing.facingDir = DIR_NORTH;
    sys_anim_controller_adapt(0.0f, NULL);
    TEST_ASSERT_EQUAL_INT(2, cmp_anim[0].current_anim);
}

void test_sys_anim_controller_sets_non_drone_walk_animation(void)
{
    ecs_gen[0] = 1;
    ecs_entity_t e = {0, 1};

    int frames_per_anim[4] = {1, 1, 1, 1};
    anim_frame_coord_t frames[4] = {
        { .col = 0, .row = 0 },
        { .col = 1, .row = 0 },
        { .col = 2, .row = 0 },
        { .col = 3, .row = 0 },
    };

    add_anim_default_named(e, 16, 16, 4, frames_per_anim, frames, 1, 4.0f);
    ecs_anim_set_names(e, 4, (const char [4][ANIM_NAME_MAX]){
        "idle_w", "walk_w", "idle_e", "walk_e"
    });
    ecs_mask[0] |= CMP_MASK(CMP_VEL);

    cmp_vel[0].facing.facingDir = DIR_EAST;
    cmp_vel[0].x = 1.0f;
    cmp_vel[0].y = 0.0f;
    sys_anim_controller_adapt(0.0f, NULL);
    TEST_ASSERT_EQUAL_INT(3, cmp_anim[0].current_anim);

    cmp_vel[0].x = 0.0f;
    cmp_vel[0].y = 0.0f;
    sys_anim_controller_adapt(0.0f, NULL);
    TEST_ASSERT_EQUAL_INT(2, cmp_anim[0].current_anim);

    cmp_vel[0].facing.facingDir = DIR_NORTH;
    cmp_anim[0].current_anim = 3;
    cmp_vel[0].x = 0.0f;
    cmp_vel[0].y = 1.0f;
    sys_anim_controller_adapt(0.0f, NULL);
    TEST_ASSERT_EQUAL_INT(3, cmp_anim[0].current_anim);

    cmp_anim[0].current_anim = 1;
    cmp_vel[0].y = 0.0f;
    sys_anim_controller_adapt(0.0f, NULL);
    TEST_ASSERT_EQUAL_INT(1, cmp_anim[0].current_anim);
}

void test_sys_anim_sprite_advances_frame_and_updates_sprite(void)
{
    ecs_gen[0] = 1;
    ecs_entity_t e = {0, 1};

    int frames_per_anim[1] = {2};
    const int frame_buffer_width = 2;
    anim_frame_coord_t frames[2] = {
        [0] = (anim_frame_coord_t){ .col = 1, .row = 0 },
        [1] = (anim_frame_coord_t){ .col = 2, .row = 0 },
    };

    add_anim_default_named(e, 8, 8, 1, frames_per_anim, frames, frame_buffer_width, 1.0f);
    cmp_spr[0].src = gfx_rect_xywh(0.0f, 0.0f, 8.0f, 8.0f);
    ecs_mask[0] |= CMP_MASK(CMP_SPR);

    sys_anim_sprite_adapt(1.1f, NULL);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 16.0f, cmp_spr[0].src.x);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.0f, cmp_spr[0].src.y);
}

void test_sys_anim_sprite_holds_last_frame_for_non_looping_anim(void)
{
    ecs_gen[0] = 1;
    ecs_entity_t e = {0, 1};

    int frames_per_anim[1] = {2};
    bool loops_per_anim[1] = {false};
    const int frame_buffer_width = 2;
    anim_frame_coord_t frames[2] = {
        [0] = (anim_frame_coord_t){ .col = 1, .row = 0 },
        [1] = (anim_frame_coord_t){ .col = 2, .row = 0 },
    };

    cmp_add_anim(e, 8, 8, 1, frames_per_anim, loops_per_anim,
                 frames, frame_buffer_width, 1.0f,
                 (const char [1][ANIM_NAME_MAX]){ "anim_0" });
    cmp_spr[0].src = gfx_rect_xywh(0.0f, 0.0f, 8.0f, 8.0f);
    ecs_mask[0] |= CMP_MASK(CMP_SPR);

    sys_anim_sprite_adapt(3.1f, NULL);
    TEST_ASSERT_EQUAL_INT(1, cmp_anim[0].frame_index);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 16.0f, cmp_spr[0].src.x);
}

void test_sys_anim_controller_sets_movement_alarm_sensor_anims(void)
{
    ecs_gen[0] = 1;
    ecs_entity_t e = {0, 1};

    int frames_per_anim[5] = {1, 1, 1, 1, 1};
    anim_frame_coord_t frames[5] = {
        { .col = 0, .row = 0 },
        { .col = 1, .row = 0 },
        { .col = 2, .row = 0 },
        { .col = 3, .row = 0 },
        { .col = 4, .row = 0 },
    };

    add_anim_default_named(e, 8, 8, 5, frames_per_anim, frames, 1, 4.0f);
    ecs_anim_set_names(e, 5, (const char [5][ANIM_NAME_MAX]){
        "sensor_sleep_idle", "sensor_wakeup", "sensor_scan_active", "sensor_alerted", "sensor_cooldown"
    });
    ecs_mask[0] |= CMP_MASK(CMP_MOVEMENT_ALARM);

    cmp_movement_alarm[0].state = ALARM_STATE_PASSIVE;
    sys_anim_controller_adapt(0.0f, NULL);
    TEST_ASSERT_EQUAL_INT(0, cmp_anim[0].current_anim);

    cmp_movement_alarm[0].state = ALARM_STATE_WARMUP;
    sys_anim_controller_adapt(0.0f, NULL);
    TEST_ASSERT_EQUAL_INT(1, cmp_anim[0].current_anim);

    cmp_movement_alarm[0].state = ALARM_STATE_ACTIVE;
    sys_anim_controller_adapt(0.0f, NULL);
    TEST_ASSERT_EQUAL_INT(2, cmp_anim[0].current_anim);

    cmp_movement_alarm[0].state = ALARM_STATE_ALERTED;
    sys_anim_controller_adapt(0.0f, NULL);
    TEST_ASSERT_EQUAL_INT(3, cmp_anim[0].current_anim);

    cmp_movement_alarm[0].state = ALARM_STATE_COOLDOWN;
    sys_anim_controller_adapt(0.0f, NULL);
    TEST_ASSERT_EQUAL_INT(4, cmp_anim[0].current_anim);

    cmp_movement_alarm[0].state = ALARM_STATE_PASSIVE;
    sys_anim_controller_adapt(0.0f, NULL);
    TEST_ASSERT_EQUAL_INT(0, cmp_anim[0].current_anim);
}

void test_cmp_add_anim_deduplicates_defs(void)
{
    ecs_gen[0] = 1;
    ecs_gen[1] = 1;
    ecs_entity_t e0 = {0, 1};
    ecs_entity_t e1 = {1, 1};

    int frames_per_anim[1] = {2};
    const int frame_buffer_width = 2;
    anim_frame_coord_t frames[2] = {
        [0] = (anim_frame_coord_t){ .col = 1, .row = 0 },
        [1] = (anim_frame_coord_t){ .col = 2, .row = 0 },
    };

    add_anim_default_named(e0, 8, 8, 1, frames_per_anim, frames, frame_buffer_width, 4.0f);
    const anim_frame_coord_t* def_frames = cmp_anim[0].frames;
    const int* def_counts = cmp_anim[0].frames_per_anim;

    add_anim_default_named(e1, 8, 8, 1, frames_per_anim, frames, frame_buffer_width, 4.0f);
    TEST_ASSERT_EQUAL_PTR(def_frames, cmp_anim[1].frames);
    TEST_ASSERT_EQUAL_PTR(def_counts, cmp_anim[1].frames_per_anim);
}

void test_sys_anim_sprite_ignores_invalid_anim_index(void)
{
    ecs_gen[0] = 1;
    ecs_entity_t e = {0, 1};

    int frames_per_anim[1] = {1};
    const int frame_buffer_width = 1;
    anim_frame_coord_t frames[1] = {
        [0] = (anim_frame_coord_t){ .col = 0, .row = 0 },
    };

    add_anim_default_named(e, 8, 8, 1, frames_per_anim, frames, frame_buffer_width, 2.0f);
    cmp_anim[0].current_anim = 2;
    cmp_anim[0].frame_index = 0;
    cmp_anim[0].current_time = 0.0f;
    cmp_spr[0].src = gfx_rect_xywh(5.0f, 6.0f, 8.0f, 8.0f);
    ecs_mask[0] |= CMP_MASK(CMP_SPR);

    sys_anim_sprite_adapt(1.0f, NULL);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 5.0f, cmp_spr[0].src.x);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 6.0f, cmp_spr[0].src.y);
}
