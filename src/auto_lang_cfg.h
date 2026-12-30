#pragma once

#include <stdbool.h>
#include <stdint.h>

#define AUTO_LANG_CFG_VERSION 2u
#define AUTO_LANG_PLUGIN_NAME "ns2-lang-auto"
#define AUTO_LANG_CFG_SD_PATH "/switch/ns2-lang-tool/auto-lang.cfg"
#define AUTO_LANG_LOG_SD_PATH "/switch/ns2-lang-tool/auto-lang.log"

typedef struct {
    char magic[4];
    uint32_t version;
    char language[8];
    uint32_t region;
    uint32_t enabled;
} AutoLangConfig;

static inline bool auto_lang_valid_language(const char *language) {
    int length = 0;
    if (!language) return false;
    for (int i = 0; i < 8; ++i) {
        const char c = language[i];
        if (!c) break;
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
              (c >= '0' && c <= '9') || c == '-'))
            return false;
        ++length;
    }
    return length >= 2 && length <= 7;
}

static inline bool auto_lang_config_valid(const AutoLangConfig *cfg) {
    if (!cfg) return false;
    if (cfg->magic[0] != 'N' || cfg->magic[1] != '2' ||
        cfg->magic[2] != 'L' || cfg->magic[3] != 'A')
        return false;
    if (cfg->version != AUTO_LANG_CFG_VERSION) return false;
    if (!auto_lang_valid_language(cfg->language)) return false;
    // Only the 5 supported regions (0..4); never China (5) or Thailand (6).
    if (cfg->region > 4) return false;
    if (cfg->enabled > 1) return false;
    return true;
}
