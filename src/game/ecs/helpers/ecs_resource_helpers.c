#include "game/ecs/helpers/ecs_resource_helpers.h"

#include "game/ecs/ecs_game.h"

#include <strings.h>

static const char* k_resource_type_names[] = {
    [RESOURCE_TYPE_FERUS]     = "Ferus",
    [RESOURCE_TYPE_NON_FERUS] = "NonFerus",
    [RESOURCE_TYPE_PLASTIC]   = "Plastic",
    [RESOURCE_TYPE_GLASS]     = "Glass",
    [RESOURCE_TYPE_BIO]       = "Bio",
};

bool resource_type_from_string(const char* s, resource_type_t* out_type)
{
    if (!out_type) return false;
    if (!s) {
        *out_type = RESOURCE_TYPE_FERUS;
        return true;
    }
    for (int i = 0; i < RESOURCE_TYPE_COUNT; ++i) {
        const char* name = k_resource_type_names[i];
        if (!name) continue;
        if (strcasecmp(name, s) == 0) {
            *out_type = (resource_type_t)i;
            return true;
        }
    }
    if (strcasecmp("RESOURCE", s) == 0) {
        *out_type = RESOURCE_TYPE_FERUS;
        return true;
    }
    // Legacy / display aliases
    if (strcasecmp("Metal", s) == 0)  { *out_type = RESOURCE_TYPE_FERUS;     return true; }
    if (strcasecmp("Iron", s) == 0)   { *out_type = RESOURCE_TYPE_FERUS;     return true; }
    if (strcasecmp("Copper", s) == 0) { *out_type = RESOURCE_TYPE_NON_FERUS; return true; }
    return false;
}

const char* resource_type_to_string(resource_type_t type)
{
    if (type < 0 || type >= RESOURCE_TYPE_COUNT) return "Resource";
    return k_resource_type_names[type];
}

resource_type_t cmp_resource_type_from_index(int idx)
{
    if (idx < 0 || idx >= ECS_MAX_ENTITIES) return RESOURCE_TYPE_FERUS;
    if ((ecs_mask[idx] & CMP_MASK(CMP_RESOURCE)) == 0) return RESOURCE_TYPE_FERUS;
    return cmp_resource_type[idx];
}

bool cmp_resource_get_refined(ecs_entity_t e)
{
    int idx = ent_index_checked(e);
    if (idx < 0) return false;
    if ((ecs_mask[idx] & CMP_MASK(CMP_RESOURCE)) == 0) return false;
    return cmp_resource_refined[idx];
}

bool cmp_resource_get_type(ecs_entity_t e, resource_type_t* out_type)
{
    int idx = ent_index_checked(e);
    if (idx < 0) return false;
    if ((ecs_mask[idx] & CMP_MASK(CMP_RESOURCE)) == 0) return false;
    if (out_type) *out_type = cmp_resource_type[idx];
    return true;
}
