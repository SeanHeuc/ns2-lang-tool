#include "app.h"
#include "auto_lang.h"
#include "debug.h"
#include "settings.h"

#include <stdio.h>
#include <string.h>

LanguageEntry kLanguages[LANGUAGE_COUNT] = {
    {"ja", "Japanese", "日本語"},
    {"en-US", "English (US)", "English (US)"},
    {"en-GB", "English (UK)", "English (UK)"},
    {"zh-Hans", "Chinese (Simplified)", "简体中文"},
    {"zh-Hant", "Chinese (Traditional)", "繁體中文"},
    {"ko", "Korean", "한국어"},
    {"fr", "French", "Français"},
    {"de", "German", "Deutsch"},
    {"it", "Italian", "Italiano"},
    {"es", "Spanish", "Español"},
    {"es-419", "Latin American Spanish", "Español (Latinoamérica)"},
    {"pt", "Portuguese", "Português"},
    {"pt-BR", "Brazilian Portuguese", "Português (Brasil)"},
    {"ru", "Russian", "Русский"},
    {"nl", "Dutch", "Nederlands"},
    {"pl", "Polish", "Polski"},
    {"th", "Thai", "ไทย"},
    {"fr-CA", "Canadian French", "Français (Canada)"},
};

RegionEntry kRegions[REGION_COUNT] = {
    {0, "Japan", "Asia"},
    {1, "Americas", "North & South America"},
    {2, "Europe", "Europe"},
    {3, "Australia / NZ", "Oceania"},
    {4, "Southeast Asia", "Southeast Asia"},
};

static const char kLocalizedRegions[LANGUAGE_COUNT][REGION_COUNT][96] = {
    // ja
    {"日本", "アメリカ", "ヨーロッパ", "オーストラリア / ニュージーランド", "東南アジア"},
    // en-US
    {"Japan", "Americas", "Europe", "Australia / NZ", "Southeast Asia"},
    // en-GB
    {"Japan", "Americas", "Europe", "Australia / NZ", "Southeast Asia"},
    // zh-Hans
    {"日本", "美洲", "欧洲", "澳大利亚 / 新西兰", "东南亚"},
    // zh-Hant
    {"日本", "美洲", "歐洲", "澳洲 / 紐西蘭", "東南亞"},
    // ko
    {"일본", "미주", "유럽", "오스트레일리아 / 뉴질랜드", "동남아시아"},
    // fr
    {"Japon", "Amériques", "Europe", "Australie / Nouvelle-Zélande", "Asie du Sud-Est"},
    // de
    {"Japan", "Amerika", "Europa", "Australien / Neuseeland", "Südostasien"},
    // it
    {"Giappone", "Americhe", "Europa", "Australia / Nuova Zelanda", "Sud-est asiatico"},
    // es
    {"Japón", "América", "Europa", "Australia / Nueva Zelanda", "Sudeste asiático"},
    // es-419
    {"Japón", "América", "Europa", "Australia / Nueva Zelanda", "Sudeste de Asia"},
    // pt
    {"Japão", "Américas", "Europa", "Austrália / Nova Zelândia", "Sudeste Asiático"},
    // pt-BR
    {"Japão", "Américas", "Europa", "Austrália / Nova Zelândia", "Sudeste Asiático"},
    // ru
    {"Япония", "Америка", "Европа", "Австралия / Новая Зеландия", "Юго-Восточная Азия"},
    // nl
    {"Japan", "Amerika", "Europa", "Australië / Nieuw-Zeeland", "Zuidoost-Azië"},
    // pl
    {"Japonia", "Ameryka", "Europa", "Australia / Nowa Zelandia", "Azja Południowo-Wschodnia"},
    // th
    {"ญี่ปุ่น", "อเมริกา", "ยุโรป", "ออสเตรเลีย / นิวซีแลนด์", "เอเชียตะวันออกเฉียงใต้"},
    // fr-CA
    {"Japon", "Amériques", "Europe", "Australie / Nouvelle-Zélande", "Asie du Sud-Est"},
};

const char *region_localized(uint32_t region, const char *language) {
    int lang = -1, reg = -1;
    for (int i = 0; i < LANGUAGE_COUNT; ++i)
        if (strcmp(language, kLanguages[i].code) == 0) { lang = i; break; }
    for (int i = 0; i < REGION_COUNT; ++i)
        if (kRegions[i].value == region) { reg = i; break; }
    if (lang < 0) lang = 1; // English (US)
    if (reg < 0) return "Unknown region";
    return kLocalizedRegions[lang][reg];
}

static bool pair_equal(const Pair *a, const Pair *b) {
    return a->region == b->region && strcmp(a->language, b->language) == 0;
}

static int find_language(const char *code) {
    for (int i = 0; i < LANGUAGE_COUNT; ++i)
        if (strcmp(code, kLanguages[i].code) == 0) return i;
    return 0;
}

static int find_region(uint32_t region) {
    for (int i = 0; i < REGION_COUNT; ++i)
        if (kRegions[i].value == region) return i;
    return 0;
}

static const char *region_name(uint32_t region) {
    for (int i = 0; i < REGION_COUNT; ++i)
        if (kRegions[i].value == region) return kRegions[i].name;
    return "Unknown";
}

static const char *language_native(const char *code) {
    for (int i = 0; i < LANGUAGE_COUNT; ++i)
        if (strcmp(code, kLanguages[i].code) == 0) return kLanguages[i].native;
    return code[0] ? code : "Unknown";
}

static void pair_text(const Pair *pair, char *out, size_t size) {
    snprintf(out, size, "%s · %s / %s",
             language_native(pair->language), pair->language, region_name(pair->region));
}

void app_init(App *app, Settings *settings) {
    memset(app, 0, sizeof(*app));
    app->settings = settings;
    app->state.screen = SCREEN_MAIN;
    snprintf(app->state.status, sizeof(app->state.status), "Starting...");
}

static void set_error(App *app, const char *title, const char *detail) {
    snprintf(app->state.status, sizeof(app->state.status), "%s", title);
    snprintf(app->state.error, sizeof(app->state.error), "%s", detail);
    app->state.screen = SCREEN_ERROR;
    app->state.ready = false;
    debug_log("%s", detail);
}

static void scroll_language(App *app) {
    if (app->state.language_index < app->state.language_scroll)
        app->state.language_scroll = app->state.language_index;
    if (app->state.language_index >= app->state.language_scroll + LANGUAGE_VISIBLE)
        app->state.language_scroll = app->state.language_index - LANGUAGE_VISIBLE + 1;
}

void app_refresh(App *app) {
    char error[192] = {0};
    app->state.ready = false;
    app->state.error[0] = 0;
    snprintf(app->state.status, sizeof(app->state.status), "Reading settings...");

    if (!app->settings->ready && !settings_open(app->settings, error, sizeof(error))) {
        set_error(app, "Cannot open kaiHEN settings", error);
        return;
    }

    Pair pair;
    memset(&pair, 0, sizeof(pair));
    if (!settings_read(app->settings, &pair, error, sizeof(error))) {
        set_error(app, "Cannot read current settings", error);
        return;
    }

    app->state.protocol = app->settings->protocol;
    app->state.current = pair;
    app->state.target = pair;
    app->state.language_index = find_language(pair.language);
    app->state.region_index = find_region(pair.region);
    app->state.language_scroll = app->state.language_index - LANGUAGE_VISIBLE / 2;
    if (app->state.language_scroll < 0) app->state.language_scroll = 0;
    if (app->state.language_scroll > LANGUAGE_COUNT - LANGUAGE_VISIBLE)
        app->state.language_scroll = LANGUAGE_COUNT - LANGUAGE_VISIBLE;
    auto_lang_read_info(&app->state.auto_info);
    app->state.ready = true;
    app->state.screen = SCREEN_MAIN;
    snprintf(app->state.status, sizeof(app->state.status), "Ready");

    char text[128];
    pair_text(&pair, text, sizeof(text));
    debug_log("%s", text);
}

static void reset_targets(App *app) {
    app->state.target = app->state.current;
    app->state.language_index = find_language(app->state.current.language);
    app->state.region_index = find_region(app->state.current.region);
    app->state.language_scroll = app->state.language_index - LANGUAGE_VISIBLE / 2;
    if (app->state.language_scroll < 0) app->state.language_scroll = 0;
    if (app->state.language_scroll > LANGUAGE_COUNT - LANGUAGE_VISIBLE)
        app->state.language_scroll = LANGUAGE_COUNT - LANGUAGE_VISIBLE;
}

static void move_language(App *app, int delta) {
    int index = app->state.language_index + delta;
    if (index < 0) index = LANGUAGE_COUNT - 1;
    if (index >= LANGUAGE_COUNT) index = 0;
    app->state.language_index = index;
    snprintf(app->state.target.language, sizeof(app->state.target.language), "%s", kLanguages[index].code);
    scroll_language(app);
    snprintf(app->state.status, sizeof(app->state.status), "Target changed");
}

static void move_region(App *app, int delta) {
    int index = app->state.region_index + delta;
    if (index < 0) index = REGION_COUNT - 1;
    if (index >= REGION_COUNT) index = 0;
    app->state.region_index = index;
    app->state.target.region = kRegions[index].value;
    snprintf(app->state.status, sizeof(app->state.status), "Target changed");
}

static bool verify_pair(App *app, const Pair *expected, const char *step,
                        char *error, size_t error_size) {
    Pair actual;
    memset(&actual, 0, sizeof(actual));
    if (!settings_read(app->settings, &actual, error, error_size))
        return false;
    if (!pair_equal(&actual, expected)) {
        snprintf(error, error_size, "%s readback differs", step);
        return false;
    }
    return true;
}

// Japanese is written before the region. The firmware accepts the
// intermediate pair and this ordering also restores anomalous pairs.
static bool move_to(App *app, const Pair *target, Pair *working,
                    char *error, size_t error_size) {
    Pair expected = *working;

    if (strcmp(target->language, "ja") == 0 && strcmp(expected.language, "ja") != 0) {
        snprintf(expected.language, sizeof(expected.language), "ja");
        if (!settings_write_language(app->settings, "ja", error, error_size))
            return false;
        if (!verify_pair(app, &expected, "Japanese step", error, error_size))
            return false;
    }

    if (expected.region != target->region) {
        expected.region = target->region;
        if (!settings_write_region(app->settings, expected.region, error, error_size))
            return false;
        if (!verify_pair(app, &expected, "region step", error, error_size))
            return false;
    }

    if (strcmp(expected.language, target->language) != 0) {
        snprintf(expected.language, sizeof(expected.language), "%s", target->language);
        if (!settings_write_language(app->settings, expected.language, error, error_size))
            return false;
        if (!verify_pair(app, &expected, "language step", error, error_size))
            return false;
    }

    *working = expected;
    return true;
}

static void apply(App *app, bool with_auto) {
    char error[192] = {0};
    const Pair before = app->state.current;
    const Pair target = app->state.target;
    Pair working = before;
    app->state.screen = SCREEN_BUSY;
    app->state.busy = true;
    snprintf(app->state.status, sizeof(app->state.status), "Applying...");

    bool ok = true;
    bool attempted = false;
    bool changed_externally = false;

    // Refuse to write over a pair that changed after the confirmation opened.
    Pair current;
    memset(&current, 0, sizeof(current));
    if (!settings_read(app->settings, &current, error, sizeof(error))) {
        ok = false;
    } else if (!pair_equal(&current, &before)) {
        ok = false;
        changed_externally = true;
        snprintf(error, sizeof(error), "settings changed since confirmation");
    }

    if (ok && !settings_begin_write(app->settings, error, sizeof(error)))
        ok = false;

    if (ok) {
        attempted = true;
        // A same-value region write checks the writer before any pair changes.
        if (before.region <= 4) {
            if (!settings_write_region(app->settings, before.region, error, sizeof(error)))
                ok = false;
            else if (!verify_pair(app, &before, "region probe", error, sizeof(error)))
                ok = false;
        }
    }

    if (ok && !move_to(app, &target, &working, error, sizeof(error)))
        ok = false;

    Pair after;
    memset(&after, 0, sizeof(after));
    if (ok) {
        if (!settings_read(app->settings, &after, error, sizeof(error)))
            ok = false;
        else if (!pair_equal(&after, &target)) {
            ok = false;
            snprintf(error, sizeof(error), "final readback differs from the target");
        }
    }

    if (ok) {
        app->state.current = after;
        app->state.target = after;
        app->state.language_index = find_language(after.language);
        app->state.region_index = find_region(after.region);
        scroll_language(app);
        app->state.result_ok = true;
        snprintf(app->state.result_title, sizeof(app->state.result_title), "Language and region applied");

        char before_text[128], after_text[128];
        pair_text(&before, before_text, sizeof(before_text));
        pair_text(&after, after_text, sizeof(after_text));
        snprintf(app->state.result_detail, sizeof(app->state.result_detail),
                 "Before:  %s\nAfter:   %s\n\n"
                 "The settings service accepted the new pair.\n"
                 "HOME and already-running software may keep the old text\n"
                 "until they reload. Games read the new language on launch.",
                 before_text, after_text);
        debug_log("apply ok");

        if (with_auto) {
            char auto_msg[384] = {0};
            const bool auto_ok = auto_lang_enable(app->settings, &after,
                                                  auto_msg, sizeof(auto_msg));
            auto_lang_read_info(&app->state.auto_info);
            size_t used = strlen(app->state.result_detail);
            if (used < sizeof(app->state.result_detail) - 1) {
                snprintf(app->state.result_detail + used,
                         sizeof(app->state.result_detail) - used,
                         "\n\n%s\n%s", auto_msg,
                         auto_ok ? "Failure log (if boot fails): sdmc:/switch/ns2-lang-tool/auto-lang.log"
                                 : "Boot auto was not enabled.");
            }
            if (auto_ok) {
                snprintf(app->state.result_title, sizeof(app->state.result_title),
                         "Applied; Set Lang on KaiHEN boot ON");
            } else {
                app->state.result_ok = false;
                snprintf(app->state.result_title, sizeof(app->state.result_title),
                         "Language applied; boot auto failed");
            }
        }
    } else {
        char original_error[192];
        snprintf(original_error, sizeof(original_error), "%s", error[0] ? error : "unknown error");

        Pair actual;
        memset(&actual, 0, sizeof(actual));
        const bool have_actual = settings_read(app->settings, &actual, error, sizeof(error));
        const bool rollback_needed = attempted &&
            (!have_actual || !pair_equal(&actual, &before));
        bool rollback_ok = true;
        if (rollback_needed) {
            Pair restored = have_actual ? actual : working;
            char rollback_error[192] = {0};
            rollback_ok = move_to(app, &before, &restored, rollback_error, sizeof(rollback_error));
            if (rollback_ok) {
                Pair check;
                memset(&check, 0, sizeof(check));
                if (!settings_read(app->settings, &check, rollback_error, sizeof(rollback_error)) ||
                    !pair_equal(&check, &before))
                    rollback_ok = false;
            }
        }

        if (rollback_needed) {
            app->state.current = rollback_ok ? before : (have_actual ? actual : working);
        } else {
            app->state.current = have_actual ? actual : before;
        }

        app->state.target = target;
        app->state.language_index = find_language(app->state.target.language);
        app->state.region_index = find_region(app->state.target.region);
        scroll_language(app);
        app->state.result_ok = false;
        snprintf(app->state.result_title, sizeof(app->state.result_title), "Apply failed");

        const char *outcome = changed_externally
            ? "Settings changed before the write; nothing was overwritten."
            : !attempted ? "No settings were written."
            : rollback_ok ? "The original pair was restored."
                          : "The original pair could not be verified.";
        char before_text[128], target_text[128];
        pair_text(&before, before_text, sizeof(before_text));
        pair_text(&target, target_text, sizeof(target_text));
        snprintf(app->state.result_detail, sizeof(app->state.result_detail),
                 "Before:  %s\nTarget:  %s\nError:   %s\n\n%s",
                 before_text, target_text, original_error, outcome);
        debug_log("apply failed");
    }

    settings_end_write(app->settings);
    snprintf(app->state.status, sizeof(app->state.status), ok ? "Applied" : "Failed");
    app->state.busy = false;
    app->state.screen = SCREEN_RESULT;
}

void app_handle(App *app, Input input) {
    if (app->state.screen == SCREEN_ERROR) {
        if (input == INPUT_ACCEPT || input == INPUT_REFRESH) app_refresh(app);
        return;
    }

    if (app->state.screen == SCREEN_RESULT) {
        if (input == INPUT_ACCEPT || input == INPUT_BACK || input == INPUT_REFRESH)
            app->state.screen = SCREEN_MAIN;
        return;
    }

    if (app->state.screen == SCREEN_BUSY) return;

    if (app->state.screen == SCREEN_AUTO) {
        if (input == INPUT_UP || input == INPUT_LEFT) {
            app->state.auto_focus = 0;
        } else if (input == INPUT_DOWN || input == INPUT_RIGHT) {
            app->state.auto_focus = 1;
        } else if (input == INPUT_BACK) {
            app->state.screen = SCREEN_MAIN;
            snprintf(app->state.status, sizeof(app->state.status), "Ready");
        } else if (input == INPUT_ACCEPT) {
            auto_lang_read_info(&app->state.auto_info);
            if (app->state.auto_focus == 0) {
                app->state.auto_ok = auto_lang_enable(
                    app->settings, &app->state.target,
                    app->state.auto_message, sizeof(app->state.auto_message));
            } else {
                app->state.auto_ok = auto_lang_disable(
                    app->settings,
                    app->state.auto_message, sizeof(app->state.auto_message));
            }
            auto_lang_read_info(&app->state.auto_info);
            if (app->state.auto_ok) {
                Pair pair;
                if (settings_read(app->settings, &pair, NULL, 0))
                    app->state.current = pair;
            }
        }
        return;
    }

    if (app->state.screen == SCREEN_CONFIRM) {
        if (input == INPUT_ACCEPT) {
            apply(app, false);
        } else if (input == INPUT_AUTO) {
            apply(app, true);
        } else if (input == INPUT_BACK) {
            app->state.screen = SCREEN_MAIN;
            snprintf(app->state.status, sizeof(app->state.status), "Cancelled");
        }
        return;
    }

    switch (input) {
    case INPUT_UP:
        if (app->state.focus == 0) move_language(app, -1);
        else move_region(app, -1);
        break;
    case INPUT_DOWN:
        if (app->state.focus == 0) move_language(app, 1);
        else move_region(app, 1);
        break;
    case INPUT_LEFT:
        app->state.focus = 0;
        break;
    case INPUT_RIGHT:
        app->state.focus = 1;
        break;
    case INPUT_ACCEPT:
        if (!app->state.ready) break;
        if (pair_equal(&app->state.current, &app->state.target)) {
            snprintf(app->state.status, sizeof(app->state.status), "Already matches current settings");
            break;
        }
        app->state.screen = SCREEN_CONFIRM;
        break;
    case INPUT_BACK:
        reset_targets(app);
        snprintf(app->state.status, sizeof(app->state.status), "Target reset to current");
        break;
    case INPUT_REFRESH:
        app_refresh(app);
        break;
    case INPUT_AUTO:
        if (!app->state.ready) break;
        auto_lang_read_info(&app->state.auto_info);
        app->state.auto_focus = 0;
        app->state.auto_message[0] = 0;
        app->state.auto_ok = true;
        app->state.screen = SCREEN_AUTO;
        break;
    case INPUT_EXIT:
        break;
    }
}

void app_shutdown(App *app) {
    settings_close(app->settings);
}
