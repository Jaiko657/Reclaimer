#include <stdarg.h>
#include <stdbool.h>

#include "engine/core/asset/asset.h"
#include "engine/core/gfx/gfx.h"
#include "engine/prefab/loading/pf_loading.h"
#include "engine/services/effects/effects.h"
#include "engine/services/effects/fx_anim_library.h"
#include "engine/services/toast/toast.h"
#include "game/ecs/ecs_game.h"
#include "game/ecs/helpers/ecs_storage_helpers.h"
#include "game/services/navigation/location_point.h"
#include "game/player_tools.h"

void asset_addref_texture(tex_handle_t h) { (void)h; }

void ai_hearing_emit_noise(float x, float y, location_area_t source_area, int noise_room_hops)
{
    (void)x; (void)y; (void)source_area; (void)noise_room_hops;
}

void ai_hearing_emit_door_event(int connector_id, ecs_entity_t source_entity)
{
    (void)connector_id;
    (void)source_entity;
}

void fx_lines_clear(void) {}
void fx_circles_clear(void) {}
void fx_arcs_clear(void) {}
void fx_sprite_anims_tick(float dt) { (void)dt; }
void fx_entity_shakes_tick(float dt) { (void)dt; }
bool fx_line_push(gfx_vec2 a, gfx_vec2 b, float width, gfx_color color)
{
    (void)a; (void)b; (void)width; (void)color;
    return true;
}
bool fx_anim_library_spawn(const char* id, gfx_vec2 pos)
{
    (void)id; (void)pos;
    return true;
}

bool location_point_equals(const location_point_t* a, const location_point_t* b)
{
    if (!a || !b) return false;
    return a->x == b->x && a->y == b->y && a->has_position == b->has_position;
}

ecs_entity_t pf_spawn_entity_from_path(const char* prefab_path, const tiled_object_t* obj)
{
    (void)prefab_path;
    (void)obj;
    return ecs_null();
}

bool player_tools_is_selected(player_tool_id_t tool)
{
    (void)tool;
    return false;
}

void ui_toast(float secs, const char* fmt, ...)
{
    (void)secs;
    (void)fmt;
}

bool ecs_storage_get(ecs_entity_t e, int out_counts[RESOURCE_TYPE_COUNT], int* out_capacity)
{
    (void)e;
    if (out_counts) {
        for (int i = 0; i < RESOURCE_TYPE_COUNT; ++i) out_counts[i] = 0;
    }
    if (out_capacity) *out_capacity = 0;
    return true;
}

void ecs_component_movement_alarm_register(void)
{
}

void ecs_component_security_system_register(void)
{
}

bool ecs_storage_add_resource(ecs_entity_t e, resource_type_t type, int count)
{
    (void)e; (void)type; (void)count;
    return true;
}

bool ecs_storage_add_item(ecs_entity_t e, item_type_t type, int count)
{
    (void)e; (void)type; (void)count;
    return true;
}

bool ecs_storage_take_random_item(ecs_entity_t e, item_type_t* out_type)
{
    (void)e;
    if (out_type) *out_type = (item_type_t)0;
    return false;
}

int ecs_storage_item_total(ecs_entity_t e)
{
    (void)e;
    return 0;
}

bool ecs_storage_take_random(ecs_entity_t e, resource_type_t* out_type)
{
    (void)e;
    if (out_type) *out_type = RESOURCE_TYPE_PLASTIC;
    return false;
}

ecs_entity_t ecs_storage_find_player(void)
{
    return ecs_null();
}

ecs_component_t CMP_MOVEMENT_ALARM = 63;
cmp_movement_alarm_t cmp_movement_alarm[ECS_MAX_ENTITIES];
ecs_component_t CMP_SECURITY_SYSTEM = 64;
cmp_security_system_t cmp_security_system[ECS_MAX_ENTITIES];

const char* resource_type_to_string(resource_type_t type)
{
    switch (type) {
        case RESOURCE_TYPE_FERUS: return "metal";
        case RESOURCE_TYPE_PLASTIC:
        default: return "plastic";
    }
}

bool resource_type_from_string(const char* s, resource_type_t* out)
{
    if (!out) return false;
    if (s && (s[0] == 'm' || s[0] == 'M')) {
        *out = RESOURCE_TYPE_FERUS;
        return true;
    }
    *out = RESOURCE_TYPE_PLASTIC;
    return true;
}

bool game_manager_should_block_input(void)
{
    return false;
}

resource_type_t cmp_resource_type_from_index(int idx)
{
    (void)idx;
    return RESOURCE_TYPE_PLASTIC;
}

void cmp_add_security_system(ecs_entity_t e)
{
    int idx = ent_index_checked(e);
    if (idx < 0) return;
    cmp_security_system[idx] = (cmp_security_system_t){0};
    ecs_mask[idx] |= CMP_MASK(CMP_SECURITY_SYSTEM);
}
