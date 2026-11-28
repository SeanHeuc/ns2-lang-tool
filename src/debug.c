#include "debug.h"

#include <stdarg.h>
#include <stdio.h>
#include <sys/stat.h>

#define DEBUG_DIR "sdmc:/switch/ns2-lang-tool"
#define DEBUG_CONFIG DEBUG_DIR "/debug.cfg"
#define DEBUG_LOG DEBUG_DIR "/debug.log"

static int enabled = -1;

bool debug_enabled(void) {
    if (enabled < 0) {
        FILE *file = fopen(DEBUG_CONFIG, "r");
        enabled = file ? 1 : 0;
        if (file) fclose(file);
    }
    return enabled == 1;
}

void debug_log(const char *format, ...) {
    if (!debug_enabled()) return;

    mkdir("sdmc:/switch", 0700);
    mkdir(DEBUG_DIR, 0700);
    FILE *file = fopen(DEBUG_LOG, "a");
    if (!file) return;

    va_list args;
    va_start(args, format);
    vfprintf(file, format, args);
    va_end(args);
    fputc('\n', file);
    fclose(file);
}
