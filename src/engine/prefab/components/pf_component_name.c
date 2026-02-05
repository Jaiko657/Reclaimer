#include "engine/prefab/components/pf_components_engine.h"
#include "engine/ecs/ecs.h"

bool pf_component_name_build(const prefab_component_t* comp, const pf_override_ctx_t* ovr, pf_component_name_t* out_name)
{
    if (!out_name) return false;

    const tiled_object_t* obj = pf_override_obj(ovr);
    const char* tmx_name = (obj && obj->name && obj->name[0] != '\0') ? obj->name : NULL;

    const char* ent_name = NULL;
    if (comp) {
        ent_name = pf_combined_value(comp, ovr, "value");
        if (!ent_name) ent_name = pf_combined_value(comp, ovr, "name");
    }

    const char* final = tmx_name ? tmx_name : ent_name;
    if (!final || final[0] == '\0') {
        return false;
    }

    out_name->name = final;
    return true;
}

static void pf_component_name_apply(ecs_entity_t e, const void* component)
{
    const pf_component_name_t* name = (const pf_component_name_t*)component;
    if (!name || !name->name || name->name[0] == '\0') return;
    cmp_add_name(e, name->name);
}

const pf_component_ops_t* pf_component_name_ops(void)
{
    static pf_component_ops_t ops = {
        .id = 0,
        .component_size = sizeof(pf_component_name_t),
        .build = (pf_build_fn)pf_component_name_build,
        .apply = pf_component_name_apply,
    };
    ops.id = CMP_NAME;
    return &ops;
}

