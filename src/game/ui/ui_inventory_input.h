#pragma once
#include <stdbool.h>

#include "engine/core/input/input.h"

void sys_inventory_input_adapt(float dt, const input_t* in);
bool ui_inventory_is_visible(void);
