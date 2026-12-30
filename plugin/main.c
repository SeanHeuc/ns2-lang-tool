#include "auto_lang_cfg.h"

#include <stdarg.h>
#include <stdio.h>
#include <switch.h>
#include <kaihen/plugin.h>

u32 __nx_applet_type = AppletType_None;
size_t __nx_heap_size = 0x200000;

void __appInit(void) {}
void __appExit(void) {}

static char g_log_buf[384];
static FsFile g_log_file;
static bool g_log_open;
static s64 g_log_offset;

static void log_line(const char *format, ...) {
    if (!g_log_open) return;
    va_list args;
    va_start(args, format);
    int n = vsnprintf(g_log_buf, sizeof(g_log_buf), format, args);
    va_end(args);
    if (n <= 0) return;
    if ((size_t)n >= sizeof(g_log_buf)) n = (int)sizeof(g_log_buf) - 1;
    g_log_buf[n] = '\n';
    n++;
    if (R_SUCCEEDED(fsFileWrite(&g_log_file, g_log_offset, g_log_buf,
                                (u64)n, FsWriteOption_Flush))) {
        g_log_offset += n;
    }
}

static void log_close(void) {
    if (g_log_open) {
        fsFileClose(&g_log_file);
        g_log_open = false;
    }
}

static void clear_log(FsFileSystem *sdcard) {
    log_close();
    fsFsDeleteFile(sdcard, AUTO_LANG_LOG_SD_PATH);
}

static void open_log(FsFileSystem *sdcard) {
    log_close();
    fsFsDeleteFile(sdcard, AUTO_LANG_LOG_SD_PATH);
    fsFsCreateDirectory(sdcard, "/switch/ns2-lang-tool");
    fsFsCreateFile(sdcard, AUTO_LANG_LOG_SD_PATH, 0, 0);
    if (R_SUCCEEDED(fsFsOpenFile(sdcard, AUTO_LANG_LOG_SD_PATH,
                                 FsOpenMode_Write, &g_log_file))) {
        g_log_offset = 0;
        g_log_open = true;
        log_line("ns2-lang-auto (Set Lang on KaiHEN boot) failure log");
        log_line("tick: 0x%llx", (unsigned long long)armGetSystemTick());
    }
}

static uint64_t pack_language(const char *language) {
    uint64_t value = 0;
    for (int i = 0; i < 8 && language[i]; ++i)
        value |= (uint64_t)(uint8_t)language[i] << (i * 8);
    return value;
}

static Result read_pair(Service *set_service, uint64_t *language, uint32_t *region) {
    Result rc = serviceDispatchOut(set_service, 0, *language);
    if (R_FAILED(rc)) return rc;
    return serviceDispatchOut(set_service, 4, *region);
}

// Returns 0 on verified success, or the failing Result (with step/detail filled).
static Result apply_once(const AutoLangConfig *cfg, const char **step,
                         char *detail, size_t detail_size) {
    Service set_service = {0};
    Service writer = {0};
    Result rc = smGetService(&set_service, "set");
    if (R_FAILED(rc)) {
        *step = "open set (read)";
        return rc;
    }
    rc = smGetService(&writer, "set:sys");
    if (R_FAILED(rc)) {
        serviceClose(&set_service);
        *step = "open set:sys via SM proxy";
        return rc;
    }

    const uint64_t target_lang = pack_language(cfg->language);
    const uint64_t ja = pack_language("ja");
    uint64_t cur_lang = 0;
    uint32_t cur_region = 0;
    rc = read_pair(&set_service, &cur_lang, &cur_region);
    *step = "read current language/region";
    if (R_FAILED(rc)) goto done;

    if (target_lang == ja && cur_lang != ja) {
        *step = "write LanguageCode (ja first)";
        rc = serviceDispatchIn(&writer, 0, ja);
        if (R_FAILED(rc)) goto done;
    }
    if (cur_region != cfg->region) {
        *step = "write RegionCode";
        rc = serviceDispatchIn(&writer, 57, cfg->region);
        if (R_FAILED(rc)) goto done;
    }
    *step = "read language after region write";
    rc = read_pair(&set_service, &cur_lang, &cur_region);
    if (R_FAILED(rc)) goto done;

    if (cur_lang != target_lang) {
        *step = "write LanguageCode (target)";
        rc = serviceDispatchIn(&writer, 0, target_lang);
        if (R_FAILED(rc)) goto done;
    }

    uint64_t verify_lang = 0;
    uint32_t verify_region = 0;
    *step = "readback verify";
    rc = read_pair(&set_service, &verify_lang, &verify_region);
    if (R_FAILED(rc)) goto done;
    if (verify_lang != target_lang || verify_region != cfg->region) {
        snprintf(detail, detail_size, "got lang 0x%llx region %u",
                 (unsigned long long)verify_lang, (unsigned)verify_region);
        *step = "verify mismatch";
        rc = MAKERESULT(Module_Libnx, LibnxError_IoError);
    }

done:
    serviceClose(&writer);
    serviceClose(&set_service);
    return rc;
}

// 1 = enabled config loaded, 0 = not enabled / no config (do nothing), -1 = error logged.
static int read_config_state(FsFileSystem *sdcard, AutoLangConfig *cfg) {
    FsFile file = {0};
    if (R_FAILED(fsFsOpenFile(sdcard, AUTO_LANG_CFG_SD_PATH, FsOpenMode_Read, &file))) {
        clear_log(sdcard);
        return 0;
    }
    u64 bytes_read = 0;
    Result rc = fsFileRead(&file, 0, cfg, sizeof(*cfg), FsReadOption_None, &bytes_read);
    fsFileClose(&file);

    if (R_FAILED(rc) || bytes_read != sizeof(*cfg)) {
        open_log(sdcard);
        log_line("config read failed: rc=0x%08x bytes=%llu (wanted %u)",
                 (unsigned)rc, (unsigned long long)bytes_read,
                 (unsigned)sizeof(*cfg));
        log_close();
        return -1;
    }
    if (!auto_lang_config_valid(cfg)) {
        open_log(sdcard);
        log_line("config invalid: ver=%u lang='%s' region=%u enabled=%u (refusing to apply)",
                 (unsigned)cfg->version, cfg->language, (unsigned)cfg->region,
                 (unsigned)cfg->enabled);
        log_close();
        return -1;
    }
    if (cfg->enabled != 1) {
        // Homebrew did not request boot auto-language: never touch settings.
        clear_log(sdcard);
        return 0;
    }
    return 1;
}

static void write_apply_failure(FsFileSystem *sdcard, const char *phase, int index,
                                const char *step, const char *detail, Result rc,
                                const AutoLangConfig *cfg) {
    open_log(sdcard);
    log_line("%s %d failed: step='%s' rc=0x%08x target='%s' region=%u",
             phase, index, step, (unsigned)rc, cfg->language, (unsigned)cfg->region);
    if (detail && detail[0]) log_line("detail: %s", detail);
    log_close();
}

int main(void) {
    Handle ready = INVALID_HANDLE;
    Result rc = pluginRuntimeInitialize(&ready);
    if (R_FAILED(rc)) return (int)rc;

    AutoLangConfig cfg = {0};
    FsFileSystem sdcard = {0};
    bool fs_open = false;
    bool sdcard_open = false;

    if (R_SUCCEEDED(fsInitialize())) {
        fs_open = true;
        if (R_SUCCEEDED(fsOpenSdCardFileSystem(&sdcard))) sdcard_open = true;
    }
    if (!sdcard_open) {
        if (fs_open) { fsExit(); fs_open = false; }
        svcSleepThread(1000000000ULL);
        if (R_SUCCEEDED(fsInitialize())) {
            fs_open = true;
            if (R_SUCCEEDED(fsOpenSdCardFileSystem(&sdcard))) sdcard_open = true;
        }
    }
    if (!sdcard_open) {
        if (fs_open) fsExit();
        if (ready != INVALID_HANDLE) svcSignalEvent(ready);
        pluginRuntimeExit();
        return 0;
    }

    const int cfg_state = read_config_state(&sdcard, &cfg);
    if (cfg_state != 1) {
        fsFsClose(&sdcard);
        fsExit();
        if (ready != INVALID_HANDLE) svcSignalEvent(ready);
        pluginRuntimeExit();
        return 0;
    }

    const char *step = NULL;
    char detail[96] = {0};
    Result last_rc = 0;
    bool ok = false;
    for (int attempt = 0; attempt < 4; ++attempt) {
        detail[0] = 0;
        last_rc = apply_once(&cfg, &step, detail, sizeof(detail));
        if (R_SUCCEEDED(last_rc)) { ok = true; break; }
        write_apply_failure(&sdcard, "apply attempt", attempt + 1,
                            step, detail, last_rc, &cfg);
        svcSleepThread(1000000000ULL);
    }
    if (ok) clear_log(&sdcard);

    if (ready != INVALID_HANDLE) svcSignalEvent(ready);

    // Re-check a few times over ~25s to catch delayed boot-time language resets,
    // then exit cleanly so no idle process is kept around.
    for (int check = 0; check < 5; ++check) {
        svcSleepThread(5000000000ULL);
        Service set_service = {0};
        bool diff = true;
        if (R_SUCCEEDED(smGetService(&set_service, "set"))) {
            uint64_t lang = 0;
            uint32_t region = 0;
            if (R_SUCCEEDED(read_pair(&set_service, &lang, &region)))
                diff = (lang != pack_language(cfg.language) || region != cfg.region);
            serviceClose(&set_service);
        }
        if (diff) {
            char rdetail[96] = {0};
            const char *rstep = NULL;
            Result rrc = apply_once(&cfg, &rstep, rdetail, sizeof(rdetail));
            if (R_SUCCEEDED(rrc)) {
                clear_log(&sdcard);
            } else {
                write_apply_failure(&sdcard, "boot re-check", check + 1,
                                    rstep, rdetail, rrc, &cfg);
            }
        }
    }

    fsFsClose(&sdcard);
    fsExit();
    pluginRuntimeExit();
    return 0;
}
