#include "auto_lang.h"
#include "auto_lang_cfg.h"
#include "debug.h"
#include "plugin_nso.h"

#include <errno.h>
#include <kaihen.h>
#include <stdio.h>
#include <string.h>
#include <switch.h>
#include <sys/stat.h>
#include <unistd.h>

#define SD_CFG "sdmc:" AUTO_LANG_CFG_SD_PATH
#define SD_SWITCH_DIR "sdmc:/switch"
#define SD_TOOL_DIR "sdmc:/switch/ns2-lang-tool"
#define SD_PLUGINS_DIR "sdmc:/kaihen/plugins"
#define SD_PLUGIN_DIR SD_PLUGINS_DIR "/" AUTO_LANG_PLUGIN_NAME
#define SD_PLUGIN_NSO SD_PLUGIN_DIR "/" AUTO_LANG_PLUGIN_NAME ".nso"
#define SD_PLUGIN_TMP SD_PLUGIN_DIR "/" AUTO_LANG_PLUGIN_NAME ".nso.tmp"
#define SD_FLAGS_DIR SD_PLUGIN_DIR "/flags"
#define SD_MANUAL_FLAG SD_FLAGS_DIR "/manual.flag"
#define SD_TOOLBOX_JSON SD_PLUGIN_DIR "/toolbox.json"
#define SD_AUTO_LOG "sdmc:" AUTO_LANG_LOG_SD_PATH

static bool file_exists(const char *path) {
    struct stat st;
    return stat(path, &st) == 0 && S_ISREG(st.st_mode);
}

static void ensure_dir(const char *path) {
    if (mkdir(path, 0700) != 0 && errno != EEXIST)
        debug_log("auto mkdir failed: %s (%d)", path, errno);
}

void auto_lang_read_info(AutoLangInfo *info) {
    memset(info, 0, sizeof(*info));
    info->installed = file_exists(SD_PLUGIN_NSO);
    info->manual_flag = file_exists(SD_MANUAL_FLAG);

    FILE *f = fopen(SD_CFG, "rb");
    if (f) {
        AutoLangConfig cfg = {0};
        const size_t got = fread(&cfg, 1, sizeof(cfg), f);
        fclose(f);
        if (got == sizeof(cfg) && auto_lang_config_valid(&cfg)) {
            info->config_valid = true;
            info->auto_enabled = cfg.enabled == 1;
            memset(&info->saved, 0, sizeof(info->saved));
            snprintf(info->saved.language, sizeof(info->saved.language),
                     "%s", cfg.language);
            info->saved.region = cfg.region;
        }
    }

    FILE *log = fopen(SD_AUTO_LOG, "rb");
    if (log) {
        info->log_exists = true;
        const size_t got = fread(info->log_preview, 1,
                                 sizeof(info->log_preview) - 1, log);
        fclose(log);
        info->log_preview[got] = '\0';
        for (size_t i = 0; i < got; ++i) {
            if (info->log_preview[i] == '\n') {
                info->log_preview[i] = ' ';
            }
        }
    }
}

static Result run_plugin_action(Settings *settings, u32 action, bool stop) {
    if (!settings->have_hen) return MAKERESULT(Module_Libnx, LibnxError_NotInitialized);

    HenPluginName name = {0};
    snprintf(name.name, sizeof(name.name), "%s", AUTO_LANG_PLUGIN_NAME);
    Result rc = henRunPluginAction(&settings->hen, &name, (HenPluginAction)action);
    if (R_FAILED(rc)) return rc;

    HenPluginActionStatus status;
    memset(&status, 0, sizeof(status));
    for (int i = 0; i < 40; ++i) {
        svcSleepThread(200000000ULL);
        rc = henGetPluginActionStatus(&settings->hen, &status);
        if (R_FAILED(rc)) return rc;
        if (status.phase == HenPluginActionPhase_Finished) {
            if (stop && (status.result == MAKERESULT(Module_Libnx, LibnxError_NotFound) ||
                         status.result == KAIHEN_RESULT_PLUGIN_UNKNOWN))
                return 0;
            return status.result;
        }
    }
    return MAKERESULT(Module_Libnx, LibnxError_Timeout);
}

bool auto_lang_enable(Settings *settings, const Pair *target,
                      char *message, size_t message_size) {
    if (!auto_lang_valid_language(target->language) || target->region > 4) {
        snprintf(message, message_size, "Invalid target language or region.");
        return false;
    }

    ensure_dir(SD_SWITCH_DIR);
    ensure_dir(SD_TOOL_DIR);
    ensure_dir("sdmc:/kaihen");
    ensure_dir(SD_PLUGINS_DIR);
    ensure_dir(SD_PLUGIN_DIR);

    // Install the bundled .nso through a temporary file so HEN never sees
    // a half-written binary.
    FILE *out = fopen(SD_PLUGIN_TMP, "wb");
    if (out) {
        const size_t written = fwrite(kPluginNso, 1, kPluginNsoSize, out);
        const int close_rc = fclose(out);
        if (written != kPluginNsoSize || close_rc != 0) {
            remove(SD_PLUGIN_TMP);
        } else {
            remove(SD_PLUGIN_NSO);
            rename(SD_PLUGIN_TMP, SD_PLUGIN_NSO);
        }
    }
    if (!file_exists(SD_PLUGIN_NSO)) {
        // Fallback: direct write if rename is unavailable.
        FILE *out = fopen(SD_PLUGIN_NSO, "wb");
        if (out) {
            const size_t written = fwrite(kPluginNso, 1, kPluginNsoSize, out);
            fclose(out);
            if (written != kPluginNsoSize) {
                snprintf(message, message_size, "Could not write plugin file to SD.");
                return false;
            }
        } else {
            snprintf(message, message_size, "Could not write plugin file to SD.");
            return false;
        }
    }

    AutoLangConfig cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.magic[0] = 'N';
    cfg.magic[1] = '2';
    cfg.magic[2] = 'L';
    cfg.magic[3] = 'A';
    cfg.version = AUTO_LANG_CFG_VERSION;
    const size_t lang_len = strnlen(target->language, sizeof(cfg.language) - 1);
    memcpy(cfg.language, target->language, lang_len);
    cfg.language[lang_len] = '\0';
    cfg.region = target->region;
    cfg.enabled = 1;

    FILE *cfg_file = fopen(SD_CFG, "wb");
    if (!cfg_file || fwrite(&cfg, 1, sizeof(cfg), cfg_file) != sizeof(cfg)) {
        if (cfg_file) fclose(cfg_file);
        snprintf(message, message_size, "Could not save auto-language config to SD.");
        return false;
    }
    fclose(cfg_file);

    // Removing manual.flag opts back in to kaiHEN 1.0.0's boot auto-start.
    // Also write auto_start:true so older plugin builds start it too.
    remove(SD_MANUAL_FLAG);
    rmdir(SD_FLAGS_DIR);
    FILE *toolbox = fopen(SD_TOOLBOX_JSON, "wb");
    if (toolbox) {
        fputs("{\"auto_start\": true, \"load_priority\": 50}\n", toolbox);
        fclose(toolbox);
    }
    remove(SD_AUTO_LOG);
    debug_log("auto enabled: %s region %u", cfg.language, (unsigned)cfg.region);

    // Also start (or restart) the plugin now so the setting applies immediately.
    Result live_rc = run_plugin_action(settings, HenPluginAction_Restart, false);
    if (R_SUCCEEDED(live_rc)) {
        snprintf(message, message_size,
                 "Enabled for %s (region %u).\n"
                 "Plugin is running now and starts at every kaiHEN boot.",
                 cfg.language, (unsigned)cfg.region);
        return true;
    }

    snprintf(message, message_size,
             "Saved for boot (%s, region %u). Live start needs kaiHEN 1.0.0 (0x%08x);\n"
             "the plugin will apply on the next kaiHEN startup.",
             cfg.language, (unsigned)cfg.region, (unsigned)live_rc);
    return true;
}

bool auto_lang_disable(Settings *settings,
                       char *message, size_t message_size) {
    ensure_dir(SD_PLUGIN_DIR);
    ensure_dir(SD_FLAGS_DIR);
    FILE *flag = fopen(SD_MANUAL_FLAG, "wb");
    if (!flag) {
        snprintf(message, message_size, "Could not create manual.flag on SD.");
        return false;
    }
    fclose(flag);
    FILE *toolbox = fopen(SD_TOOLBOX_JSON, "wb");
    if (toolbox) {
        fputs("{\"auto_start\": false, \"load_priority\": 50}\n", toolbox);
        fclose(toolbox);
    }

    // Also mark enabled=0 in the config so the plugin refuses to apply
    // anything even if it is started by hand.
    FILE *cfg_file = fopen(SD_CFG, "rb+");
    if (cfg_file) {
        AutoLangConfig cfg = {0};
        if (fread(&cfg, 1, sizeof(cfg), cfg_file) == sizeof(cfg) &&
            auto_lang_config_valid(&cfg)) {
            cfg.enabled = 0;
            rewind(cfg_file);
            fwrite(&cfg, 1, sizeof(cfg), cfg_file);
        }
        fclose(cfg_file);
    }
    remove(SD_AUTO_LOG);

    // Stops the running instance too, when HEN supports plugin actions.
    Result live_rc = run_plugin_action(settings, HenPluginAction_Stop, true);
    debug_log("auto disabled: manual.flag written, stop rc 0x%08x", (unsigned)live_rc);
    if (R_SUCCEEDED(live_rc) || live_rc == MAKERESULT(Module_Libnx, LibnxError_NotFound) ||
        live_rc == KAIHEN_RESULT_PLUGIN_UNKNOWN) {
        snprintf(message, message_size,
                 "Set Lang on KaiHEN boot is OFF. The plugin will not auto-start.");
    } else {
        snprintf(message, message_size,
                 "Disabled auto-start (manual.flag written).\n"
                 "A running instance may keep running until reboot (0x%08x).",
                 (unsigned)live_rc);
    }
    return true;
}
