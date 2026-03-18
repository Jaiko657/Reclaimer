#include "engine/ecs/components/ecs_components_engine.h"

#include "engine/core/logger/logger.h"

#include <string.h>

ecs_component_t CMP_BILLBOARD;
cmp_billboard_t cmp_billboard[ECS_MAX_ENTITIES];

void ecs_component_billboard_register(void)
{
    CMP_BILLBOARD = ecs_component_register("BILLBOARD");
}

void cmp_add_billboard(ecs_entity_t e, const char* text, float y_off, float linger, billboard_state_t state)
{
    int i = ent_index_checked(e);
    if (i < 0) return;
    if ((ecs_mask[i] & CMP_MASK(CMP_TRIGGER)) != CMP_MASK(CMP_TRIGGER)) {
        LOGC(LOGCAT_ECS, LOG_LVL_WARN, "Billboard added to entity without trigger. ENTITY: %i, %i", e.idx, e.gen);
    }
    strncpy(cmp_billboard[i].text, text, sizeof(cmp_billboard[i].text) - 1);
    cmp_billboard[i].text[sizeof(cmp_billboard[i].text) - 1] = '\0';
    cmp_billboard[i].y_offset = y_off;
    cmp_billboard[i].linger = linger;
    cmp_billboard[i].timer = 0.0f;
    cmp_billboard[i].state = state;
    ecs_mask[i] |= CMP_MASK(CMP_BILLBOARD);
}
