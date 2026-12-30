#include "auto_lang_cfg.h"

#include <switch.h>
#include <kaihen/plugin.h>

u32 __nx_applet_type = AppletType_None;
size_t __nx_heap_size = 0x200000;

void __appInit(void) {}
void __appExit(void) {}

static uint64_t pack_language(const char *language) {
    uint64_t value = 0;
    for (int i = 0; i < 8 && language[i]; ++i)
        value |= (uint64_t)(uint8_t)language[i] << (i * 8);
    return value;
}

static bool read_pair(Service *set_service, uint64_t *language, uint32_t *region) {
    if (R_FAILED(serviceDispatchOut(set_service, 0, *language))) return false;
    if (R_FAILED(serviceDispatchOut(set_service, 4, *region))) return false;
    return true;
}

static void apply_config(const AutoLangConfig *cfg) {
    Service set_service = {0};
    Service writer = {0};
    if (R_FAILED(smGetService(&set_service, "set"))) return;
    if (R_FAILED(smGetService(&writer, "set:sys"))) {
        serviceClose(&set_service);
        return;
    }

    const uint64_t target_language = pack_language(cfg->language);
    const uint64_t ja = pack_language("ja");
    for (int attempt = 0; attempt < 3; ++attempt) {
        uint64_t current_language = 0;
        uint32_t current_region = 0;
        bool ok = read_pair(&set_service, &current_language, &current_region);

        // Japanese first when moving to Japanese, then the region, then the
        // target language: the same ordering as the homebrew.
        if (ok && target_language == ja && current_language != ja)
            ok = R_SUCCEEDED(serviceDispatchIn(&writer, 0, ja));
        if (ok && cfg->region <= 4 && current_region != cfg->region)
            ok = R_SUCCEEDED(serviceDispatchIn(&writer, 57, cfg->region));
        if (ok) {
            uint32_t after_region = 0;
            if (read_pair(&set_service, &current_language, &after_region))
                current_region = after_region;
            if (current_language != target_language)
                ok = R_SUCCEEDED(serviceDispatchIn(&writer, 0, target_language));
        }

        uint64_t verify_language = 0;
        uint32_t verify_region = 0;
        if (ok && read_pair(&set_service, &verify_language, &verify_region) &&
            verify_language == target_language && verify_region == cfg->region)
            break;
        svcSleepThread(200000000ULL);
    }

    serviceClose(&writer);
    serviceClose(&set_service);
}

static bool load_config(AutoLangConfig *cfg) {
    FsFileSystem sdcard = {0};
    FsFile file = {0};
    bool ok = false;

    if (R_FAILED(fsInitialize())) return false;
    if (R_FAILED(fsOpenSdCardFileSystem(&sdcard))) {
        fsExit();
        return false;
    }
    if (R_SUCCEEDED(fsFsOpenFile(&sdcard, AUTO_LANG_CFG_SD_PATH,
                                 FsOpenMode_Read, &file))) {
        u64 bytes_read = 0;
        if (R_SUCCEEDED(fsFileRead(&file, 0, cfg, sizeof(*cfg),
                                  FsReadOption_None, &bytes_read)) &&
            bytes_read == sizeof(*cfg) && auto_lang_config_valid(cfg)) {
            ok = true;
        }
        fsFileClose(&file);
    }
    fsFsClose(&sdcard);
    fsExit();
    return ok;
}

int main(void) {
    Handle ready = INVALID_HANDLE;
    Result rc = pluginRuntimeInitialize(&ready);
    if (R_FAILED(rc)) return (int)rc;

    AutoLangConfig cfg = {0};
    const bool loaded = load_config(&cfg);
    if (loaded) apply_config(&cfg);

    if (ready != INVALID_HANDLE) svcSignalEvent(ready);

    // One delayed check in case an early system fallback rewrote the pair
    // right after kaiHEN started. Afterwards the plugin idles so HEN keeps
    // reporting it as running and can stop or restart it cleanly.
    if (loaded) {
        svcSleepThread(2000000000ULL);
        apply_config(&cfg);
    }

    for (;;) svcSleepThread(3600000000000ULL);
}
