#include "game/ecs/ecs_game.h"
#include "engine/core/asset/asset.h"
#include "engine/core/logger/logger.h"

ComponentMask   ecs_mask[ECS_MAX_ENTITIES];
uint32_t        ecs_gen[ECS_MAX_ENTITIES];
uint32_t        ecs_next_gen[ECS_MAX_ENTITIES];

ecs_component_t CMP_ROLE = 11;
ecs_component_t CMP_GRAV_GUN = 10;
ecs_component_t CMP_AI_TASK = 12;
ecs_component_t CMP_MOVEMENT_ALARM = 13;
ecs_component_t CMP_MECH_ACTION = 14;

cmp_role_t cmp_role[ECS_MAX_ENTITIES];
cmp_mech_action_t cmp_mech_action[ECS_MAX_ENTITIES];
cmp_ai_task_t cmp_ai_task[ECS_MAX_ENTITIES];
cmp_movement_alarm_t cmp_movement_alarm[ECS_MAX_ENTITIES];

static ecs_entity_t g_player = {0, 0};
static ecs_component_t g_next_stub_component = 64;

void ecs_anim_stub_set_player(ecs_entity_t e)
{
    g_player = e;
    if (e.idx < ECS_MAX_ENTITIES && ecs_gen[e.idx] == e.gen && e.gen != 0) {
        ecs_mask[e.idx] |= CMP_MASK(CMP_ROLE);
    }
}

int ent_index_checked(ecs_entity_t e)
{
    return (e.idx < ECS_MAX_ENTITIES && ecs_gen[e.idx] == e.gen && e.gen != 0) ? (int)e.idx : -1;
}

bool ecs_alive_idx(int i)
{
    return ecs_gen[i] != 0;
}

ecs_entity_t handle_from_index(int i)
{
    if (i < 0 || i >= ECS_MAX_ENTITIES || ecs_gen[i] == 0) return ecs_null();
    return (ecs_entity_t){ (uint32_t)i, ecs_gen[i] };
}

ecs_entity_t find_player_handle(void)
{
    return g_player;
}

void ecs_register_component_destroy_hook(ecs_component_t comp, ecs_component_hook_fn fn)
{
    (void)comp;
    (void)fn;
}

ecs_component_t ecs_component_register(const char* name)
{
    (void)name;
    return g_next_stub_component++;
}

void ecs_register_name_component_hooks(void)
{
}

void ecs_register_phys_body_create_hook(ecs_component_hook_fn fn)
{
    (void)fn;
}

tex_handle_t asset_acquire_texture(const char* path)
{
    (void)path;
    return (tex_handle_t){1, 1};
}

void asset_addref_texture(tex_handle_t h)
{
    (void)h;
}

void asset_release_texture(tex_handle_t h)
{
    (void)h;
}

bool asset_texture_valid(tex_handle_t h)
{
    (void)h;
    return true;
}

void name_entity_map_on_add_component(int idx)
{
    (void)idx;
}

void name_entity_map_on_destroy_entity(int idx)
{
    (void)idx;
}

bool world_has_map(void)
{
    return true;
}

bool world_resolve_rect_axis_px(float* cx, float* cy, float hx, float hy, bool resolve_x)
{
    (void)cx;
    (void)cy;
    (void)hx;
    (void)hy;
    (void)resolve_x;
    return false;
}

bool world_resolve_rect_mtv_px(float* cx, float* cy, float hx, float hy)
{
    (void)cx;
    (void)cy;
    (void)hx;
    (void)hy;
    return false;
}

void fx_lines_clear(void) {}
void fx_circles_clear(void) {}
void fx_arcs_clear(void) {}
void fx_sprite_anims_tick(float dt) { (void)dt; }
void fx_entity_shakes_tick(float dt) { (void)dt; }

bool log_would_log(log_level_t lvl)
{
    (void)lvl;
    return true;
}

void log_msg(log_level_t lvl, const log_cat_t* cat, const char* fmt, ...)
{
    (void)lvl; (void)cat; (void)fmt;
}
