#pragma once
#include <stdbool.h>

bool debug_enabled(void);
void debug_log(const char *format, ...);
