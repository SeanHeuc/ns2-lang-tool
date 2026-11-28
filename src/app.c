#include "app.h"
#include "settings.h"

#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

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
    {4, "Hong Kong / Taiwan / Korea", "East Asia"},
    {5, "China", "Mainland China"},
    {6, "Thailand", "Southeast Asia"},
};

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
    snprintf(out, size, "%s (%s) / %s",
             language_native(pair->language), pair->language, region_name(pair->region));
}

static void log_line(const char *text) {
    mkdir("sdmc:/switch", 0700);
    mkdir("sdmc:/switch/ns2-lang-tool", 0700);
    FILE *file = fopen("sdmc:/switch/ns2-lang-tool/last.log", "a");
    if (!file) return;
    fprintf(file, "%s\n", text);
    fclose(file);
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
    log_line(detail);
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
    app->state.ready = true;
    app->state.screen = SCREEN_MAIN;
    snprintf(app->state.status, sizeof(app->state.status), "Ready");

    char text[128];
    pair_text(&pair, text, sizeof(text));
    log_line(text);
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

static void apply(App *app) {
    char error[192] = {0};
    const Pair before = app->state.current;
    const Pair target = app->state.target;
    app->state.screen = SCREEN_BUSY;
    app->state.busy = true;
    snprintf(app->state.status, sizeof(app->state.status), "Applying...");

    bool ok = true;
    bool region_written = false;
    bool language_written = false;

    if (target.region != before.region) {
        if (settings_write_region(app->settings, target.region, error, sizeof(error)))
            region_written = true;
        else
            ok = false;
    }
    if (ok && strcmp(target.language, before.language) != 0) {
        if (settings_write_language(app->settings, target.language, error, sizeof(error)))
            language_written = true;
        else
            ok = false;
    }

    Pair after;
    memset(&after, 0, sizeof(after));
    if (ok) {
        if (!settings_read(app->settings, &after, error, sizeof(error)))
            ok = false;
        else if (!pair_equal(&after, &target)) {
            ok = false;
            snprintf(error, sizeof(error), "settings readback differs from the target");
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
        log_line("apply ok");
    } else {
        char original_error[192];
        snprintf(original_error, sizeof(original_error), "%s", error[0] ? error : "unknown error");
        bool rollback_ok = true;
        if (region_written) {
            char rollback_error[192] = {0};
            if (!settings_write_region(app->settings, before.region, rollback_error, sizeof(rollback_error)))
                rollback_ok = false;
        }
        if (language_written) {
            char rollback_error[192] = {0};
            if (!settings_write_language(app->settings, before.language, rollback_error, sizeof(rollback_error)))
                rollback_ok = false;
        }

        Pair restored;
        memset(&restored, 0, sizeof(restored));
        if (!settings_read(app->settings, &restored, error, sizeof(error)))
            rollback_ok = false;
        else if (!pair_equal(&restored, &before))
            rollback_ok = false;

        app->state.current = restored.language[0] ? restored : before;
        app->state.target = target;
        app->state.language_index = find_language(app->state.target.language);
        app->state.region_index = find_region(app->state.target.region);
        scroll_language(app);
        app->state.result_ok = false;
        snprintf(app->state.result_title, sizeof(app->state.result_title), "Apply failed");

        char before_text[128], target_text[128];
        pair_text(&before, before_text, sizeof(before_text));
        pair_text(&target, target_text, sizeof(target_text));
        snprintf(app->state.result_detail, sizeof(app->state.result_detail),
                 "Before:  %s\nTarget:  %s\nError:   %s\n\n%s",
                 before_text, target_text, original_error,
                 rollback_ok ? "The original pair was restored."
                             : "The original pair could not be verified.");
        log_line("apply failed");
    }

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

    if (app->state.screen == SCREEN_CONFIRM) {
        if (input == INPUT_ACCEPT) {
            apply(app);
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
    case INPUT_EXIT:
        break;
    }
}

void app_shutdown(App *app) {
    settings_close(app->settings);
}
