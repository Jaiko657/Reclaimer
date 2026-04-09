#pragma once

#if DEBUG_BUILD

#include "engine/ecs/ecs.h"

void debug_command_register_inspect_entity(void);

// Logs a uniform [inspect] dump for the given entity:
//   [inspect] entity=N gen=G mask=0x... pos=(x.x, y.y)
//     <debug_str for each present component>
// Used by both the inspect_entity debug command and inspect_tool's click handler.
void inspect_entity_dump(ecs_entity_t e);

#endif
