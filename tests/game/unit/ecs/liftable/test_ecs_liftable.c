#include "unity.h"

#include "game/ecs/ecs_game.h"
#include "engine/core/input/input.h"
#include "engine/core/input/input_engine_actions.h"
#include "engine/ecs/ecs_physics.h"
#include "game/game_actions.h"
#include "game/game_fx_ids.h"
#include "engine/services/effects/fx_anim_library.h"
#include "engine/services/effects/effects.h"
#include "ecs_liftable_stubs.h"

#include <string.h>

void sys_grav_gun_input_adapt(float dt, const input_t* in);
void sys_grav_gun_motion_adapt(float dt, const input_t* in);

void setUp(void)
{
    CMP_POS = 0;
    CMP_VEL = 1;
    CMP_SPR = 2;
    CMP_COL = 3;
    CMP_PHYS_BODY = 4;
    CMP_ROLE = 5;
    CMP_LIFTABLE = 6;
    CMP_GRAV_GUN = 7;
    CMP_GUN_CHARGER = 8;
    CMP_RESOURCE = 9;

    input_engine_register_actions();
    input_actions_game_register();
    fx_anim_library_init();
    {
        static const fx_sprite_anim_desc_t drop_dust = {
            .texture_path = "assets/images/dust.png",
            .frame_w = 32,
            .frame_h = 32,
            .start_col = 0,
            .start_row = 0,
            .frame_count = 5,
            .fps = 12.f,
            .pos = { 0.0f, 0.0f },
            .origin = { .x = 16.0f, .y = 32.0f },
            .rotation_deg = 0.0f,
            .tint = { .r = 1.0f, .g = 1.0f, .b = 1.0f, .a = 1.0f },
            .use_existing_texture = false,
        };
        TEST_ASSERT_TRUE(fx_anim_library_register(GAME_FX_DROP_DUST, &drop_dust));
    }
    memset(ecs_mask, 0, sizeof(ecs_mask));
    memset(ecs_gen, 0, sizeof(ecs_gen));
    memset(cmp_pos, 0, sizeof(cmp_pos));
    memset(cmp_vel, 0, sizeof(cmp_vel));
    memset(cmp_role, 0, sizeof(cmp_role));
    memset(cmp_liftable, 0, sizeof(cmp_liftable));
    memset(cmp_grav_gun, 0, sizeof(cmp_grav_gun));
    memset(cmp_phys_body, 0, sizeof(cmp_phys_body));
    memset(cmp_col, 0, sizeof(cmp_col));
}

void tearDown(void)
{
    fx_anim_library_shutdown();
}

void test_grav_gun_grab_and_release(void)
{
    ecs_gen[0] = 1;
    ecs_mask[0] = CMP_MASK(CMP_POS) | CMP_MASK(CMP_ROLE) | CMP_MASK(CMP_PHYS_BODY);
    cmp_role[0].role = ROLE_PLAYER;
    cmp_pos[0] = (cmp_position_t){ 0.0f, 0.0f };
    const unsigned int player_bit = phys_tag_bit("player");
    cmp_phys_body[0].category_bits = player_bit;

    ecs_gen[1] = 1;
    ecs_mask[1] = CMP_MASK(CMP_POS) | CMP_MASK(CMP_PHYS_BODY) | CMP_MASK(CMP_COL) | CMP_MASK(CMP_LIFTABLE);
    cmp_pos[1] = (cmp_position_t){ 10.0f, 0.0f };
    cmp_col[1] = (cmp_collider_t){ 3.0f, 3.0f };
    cmp_phys_body[1].type = PHYS_DYNAMIC;
    cmp_liftable[1].state = GRAV_GUN_STATE_FREE;
    cmp_liftable[1].pickup_distance = 20.0f;
    cmp_liftable[1].pickup_radius = 5.0f;

    ecs_gen[2] = 1;
    ecs_mask[2] = CMP_MASK(CMP_GRAV_GUN);
    cmp_grav_gun[2].held = true;
    cmp_grav_gun[2].holder = (ecs_entity_t){0, 1};
    cmp_grav_gun[2].charge = 1.0f;
    cmp_grav_gun[2].max_charge = 1.0f;
    cmp_role[0].transient.player.held_gun = (ecs_entity_t){2, 1};

    grav_gun_stub_set_player((ecs_entity_t){0, 1});

    input_t in = {0};
    in.down = (1ull << ACT_MOUSE_L);
    in.pressed = (1ull << ACT_MOUSE_L);
    in.mouse.x = 10.0f;
    in.mouse.y = 0.0f;
    sys_grav_gun_input_adapt(0.0f, &in);

    TEST_ASSERT_EQUAL_INT(GRAV_GUN_STATE_HELD, cmp_liftable[1].state);
    TEST_ASSERT_EQUAL_UINT32(0u, cmp_liftable[1].holder.idx);
    TEST_ASSERT_EQUAL_UINT32(0xFFFFFFFFu & ~player_bit, cmp_phys_body[1].mask_bits);

    input_t release = {0};
    sys_grav_gun_input_adapt(0.0f, &release);

    TEST_ASSERT_EQUAL_INT(GRAV_GUN_STATE_FREE, cmp_liftable[1].state);
    TEST_ASSERT_EQUAL_UINT32(0u, cmp_phys_body[1].mask_bits);
}

void test_grav_gun_motion_updates_velocity(void)
{
    ecs_gen[0] = 1;
    ecs_mask[0] = CMP_MASK(CMP_POS) | CMP_MASK(CMP_ROLE) | CMP_MASK(CMP_PHYS_BODY);
    cmp_role[0].role = ROLE_PLAYER;
    cmp_pos[0] = (cmp_position_t){ 0.0f, 0.0f };

    ecs_gen[1] = 1;
    ecs_mask[1] = CMP_MASK(CMP_POS) | CMP_MASK(CMP_PHYS_BODY) | CMP_MASK(CMP_LIFTABLE);
    cmp_pos[1] = (cmp_position_t){ 0.0f, 0.0f };
    cmp_phys_body[1].type = PHYS_DYNAMIC;
    cmp_liftable[1].state = GRAV_GUN_STATE_HELD;
    cmp_liftable[1].holder = (ecs_entity_t){0, 1};
    cmp_liftable[1].max_hold_distance = 50.0f;
    cmp_liftable[1].follow_gain = 5.0f;
    cmp_liftable[1].max_speed = 100.0f;
    cmp_liftable[1].damping = 1.0f;

    ecs_gen[2] = 1;
    ecs_mask[2] = CMP_MASK(CMP_GRAV_GUN);
    cmp_grav_gun[2].held = true;
    cmp_grav_gun[2].holder = (ecs_entity_t){0, 1};
    cmp_grav_gun[2].charge = 1.0f;
    cmp_grav_gun[2].max_charge = 1.0f;
    cmp_role[0].transient.player.held_gun = (ecs_entity_t){2, 1};

    input_t in = {0};
    in.down = (1ull << ACT_MOUSE_L);
    in.mouse.x = 20.0f;
    in.mouse.y = 0.0f;
    sys_grav_gun_motion_adapt(1.0f, &in);

    TEST_ASSERT_TRUE((ecs_mask[1] & CMP_MASK(CMP_VEL)) != 0);
    TEST_ASSERT_TRUE(cmp_vel[1].x > 0.0f);
    TEST_ASSERT_EQUAL_INT(GRAV_GUN_STATE_HELD, cmp_liftable[1].state);
}
