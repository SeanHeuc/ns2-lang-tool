#pragma once
#include "app.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <switch.h>

typedef struct Settings {
    Service ro;
    Service hen;
    Service get;
    Service writer;
    bool have_hen;
    bool have_get;
    bool have_writer;
    bool ready;
    uint32_t protocol;
} Settings;

void settings_init(Settings *settings);
void settings_close(Settings *settings);
bool settings_open(Settings *settings, char *error, size_t error_size);
bool settings_read(Settings *settings, Pair *pair, char *error, size_t error_size);
bool settings_begin_write(Settings *settings, char *error, size_t error_size);
void settings_end_write(Settings *settings);
bool settings_write_region(Settings *settings, uint32_t region, char *error, size_t error_size);
bool settings_write_language(Settings *settings, const char *language, char *error, size_t error_size);
