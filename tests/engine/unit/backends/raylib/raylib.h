#pragma once

#include "../../core/input/raylib.h"

#include <stdarg.h>

#define LOG_ALL 0
#define LOG_TRACE 1
#define LOG_DEBUG 2
#define LOG_INFO 3
#define LOG_WARNING 4
#define LOG_ERROR 5
#define LOG_FATAL 6
#define LOG_NONE 7

typedef void (*TraceLogCallback)(int logLevel, const char* text, va_list args);

void SetTraceLogCallback(TraceLogCallback callback);
double GetTime(void);
float GetFrameTime(void);
int GetFPS(void);
