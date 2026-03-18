#pragma once

#include <stdint.h>

void effects_test_ecs_reset(void);
void effects_test_ecs_make_alive(uint32_t idx, uint32_t gen);
void effects_test_ecs_kill(uint32_t idx);

int effects_test_asset_release_count(void);
void effects_test_asset_release_count_reset(void);
