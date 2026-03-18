#include "effects_stubs.h"

#include "engine/core/asset/asset.h"
#include "engine/ecs/core/ecs_core.h"

#include <string.h>

ComponentMask ecs_mask[ECS_MAX_ENTITIES];
uint32_t ecs_gen[ECS_MAX_ENTITIES];
uint32_t ecs_next_gen[ECS_MAX_ENTITIES];
ecs_component_hook_fn phys_body_create_hook = NULL;

static int g_asset_release_count;

void effects_test_ecs_reset(void)
{
    memset(ecs_mask, 0, sizeof(ecs_mask));
    memset(ecs_gen, 0, sizeof(ecs_gen));
    memset(ecs_next_gen, 0, sizeof(ecs_next_gen));
}

void effects_test_ecs_make_alive(uint32_t idx, uint32_t gen)
{
    if (idx >= ECS_MAX_ENTITIES) return;
    ecs_gen[idx] = gen;
}

void effects_test_ecs_kill(uint32_t idx)
{
    if (idx >= ECS_MAX_ENTITIES) return;
    ecs_gen[idx] = 0;
}

int ent_index_checked(ecs_entity_t e)
{
    return (e.idx < ECS_MAX_ENTITIES && ecs_gen[e.idx] == e.gen && e.gen != 0) ? (int)e.idx : -1;
}

int ent_index_unchecked(ecs_entity_t e)
{
    return (int)e.idx;
}

bool ecs_alive_idx(int i)
{
    return i >= 0 && (size_t)i < ECS_MAX_ENTITIES && ecs_gen[i] != 0;
}

bool ecs_alive_handle(ecs_entity_t e)
{
    return ent_index_checked(e) >= 0;
}

ecs_entity_t handle_from_index(int i)
{
    if (i < 0 || (size_t)i >= ECS_MAX_ENTITIES) {
        return (ecs_entity_t){0, 0 };
    }
    return (ecs_entity_t){ (uint32_t)i, ecs_gen[i] };
}

float clampf(float v, float a, float b)
{
    return (v < a) ? a : ((v > b) ? b : v);
}

void ecs_register_component_destroy_hook(ecs_component_t comp, ecs_component_hook_fn fn)
{
    (void)comp;
    (void)fn;
}

void ecs_register_phys_body_create_hook(ecs_component_hook_fn fn)
{
    (void)fn;
}

tex_handle_t asset_acquire_texture(const char* path)
{
    (void)path;
    return (tex_handle_t){ 1, 1 };
}

void asset_release_texture(tex_handle_t h)
{
    (void)h;
    g_asset_release_count++;
}

bool asset_texture_valid(tex_handle_t h)
{
    return h.idx != 0;
}

int effects_test_asset_release_count(void)
{
    return g_asset_release_count;
}

void effects_test_asset_release_count_reset(void)
{
    g_asset_release_count = 0;
}
