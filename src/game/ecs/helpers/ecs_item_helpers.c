#include "game/ecs/helpers/ecs_item_helpers.h"

#include <strings.h>

static const char* k_item_type_names[] = {
    [ITEM_TYPE_PIPE_SEGMENT]   = "PipeSegment",
    [ITEM_TYPE_CABLE_BUNDLE]   = "CableBundle",
    [ITEM_TYPE_PEN_PIECE]      = "PenPiece",
    [ITEM_TYPE_BROKEN_SCREEN]  = "BrokenScreen",
    [ITEM_TYPE_CASING_FRAGMENT] = "CasingFragment",
    [ITEM_TYPE_PLASTIC_BOTTLE] = "PlasticBottle",
};

static const resource_type_t k_item_yields[] = {
    [ITEM_TYPE_PIPE_SEGMENT]   = RESOURCE_TYPE_FERUS,
    [ITEM_TYPE_CABLE_BUNDLE]   = RESOURCE_TYPE_NON_FERUS,
    [ITEM_TYPE_PEN_PIECE]      = RESOURCE_TYPE_PLASTIC,
    [ITEM_TYPE_BROKEN_SCREEN]  = RESOURCE_TYPE_NON_FERUS,
    [ITEM_TYPE_CASING_FRAGMENT] = RESOURCE_TYPE_PLASTIC,
    [ITEM_TYPE_PLASTIC_BOTTLE] = RESOURCE_TYPE_PLASTIC,
};

static const char* k_item_prefab_paths[] = {
    [ITEM_TYPE_PIPE_SEGMENT]   = "assets/prefabs/item_pipe_segment.ent",
    [ITEM_TYPE_CABLE_BUNDLE]   = "assets/prefabs/item_cable_bundle.ent",
    [ITEM_TYPE_PEN_PIECE]      = "assets/prefabs/item_pen_piece.ent",
    [ITEM_TYPE_BROKEN_SCREEN]  = "assets/prefabs/item_broken_screen.ent",
    [ITEM_TYPE_CASING_FRAGMENT] = "assets/prefabs/item_casing_fragment.ent",
    [ITEM_TYPE_PLASTIC_BOTTLE] = "assets/prefabs/item_plastic_bottle.ent",
};

static const char* k_material_prefab_paths[] = {
    [RESOURCE_TYPE_FERUS]     = "assets/prefabs/material_ferus.ent",
    [RESOURCE_TYPE_NON_FERUS] = "assets/prefabs/material_nonferus.ent",
    [RESOURCE_TYPE_PLASTIC]   = "assets/prefabs/material_plastic.ent",
    [RESOURCE_TYPE_GLASS]     = "assets/prefabs/material_glass.ent",
    [RESOURCE_TYPE_BIO]       = "assets/prefabs/material_bio.ent",
};

resource_type_t item_type_yields(item_type_t t)
{
    if (t < 0 || t >= ITEM_TYPE_COUNT) return RESOURCE_TYPE_FERUS;
    return k_item_yields[t];
}

const char* item_type_to_string(item_type_t t)
{
    if (t < 0 || t >= ITEM_TYPE_COUNT) return "Item";
    return k_item_type_names[t];
}

bool item_type_from_string(const char* s, item_type_t* out)
{
    if (!out || !s) return false;
    for (int i = 0; i < ITEM_TYPE_COUNT; ++i) {
        if (k_item_type_names[i] && strcasecmp(k_item_type_names[i], s) == 0) {
            *out = (item_type_t)i;
            return true;
        }
    }
    return false;
}

const char* item_prefab_path(item_type_t t)
{
    if (t < 0 || t >= ITEM_TYPE_COUNT) return k_item_prefab_paths[0];
    return k_item_prefab_paths[t];
}

const char* material_prefab_path(resource_type_t t)
{
    if (t < 0 || t >= RESOURCE_TYPE_COUNT) return k_material_prefab_paths[0];
    return k_material_prefab_paths[t];
}

item_type_t cmp_item_type_from_index(int idx)
{
    if (idx < 0 || idx >= ECS_MAX_ENTITIES) return ITEM_TYPE_PIPE_SEGMENT;
    if ((ecs_mask[idx] & CMP_MASK(CMP_ITEM)) == 0) return ITEM_TYPE_PIPE_SEGMENT;
    return cmp_item_type[idx];
}
