#pragma once

#include <stddef.h>

#include "engine/ecs/ecs.h"

void debug_handle_ref_format(ecs_entity_t handle, char* out, size_t out_cap);
