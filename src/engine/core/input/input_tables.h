#pragma once

#include "engine/core/input/input.h"

const char* input_key_name(input_key key);
bool input_key_from_name(const char* name, input_key* out_key);
