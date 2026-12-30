#pragma once

#include "app.h"
#include "settings.h"

#include <stdbool.h>
#include <stddef.h>

void auto_lang_read_info(AutoLangInfo *info);
bool auto_lang_enable(Settings *settings, const Pair *target,
                      char *message, size_t message_size);
bool auto_lang_disable(Settings *settings,
                       char *message, size_t message_size);
