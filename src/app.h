#pragma once
#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint32_t region;
    char language[9];
} Pair;

typedef struct {
    const char *code;
    const char *name;
    const char *native;
} LanguageEntry;

typedef struct {
    uint32_t value;
    const char *name;
    const char *detail;
} RegionEntry;

enum {
    LANGUAGE_COUNT = 18,
    REGION_COUNT = 5,
    LANGUAGE_VISIBLE = 9,
};

extern LanguageEntry kLanguages[LANGUAGE_COUNT];
extern RegionEntry kRegions[REGION_COUNT];

const char *region_localized(uint32_t region, const char *language);

typedef enum {
    SCREEN_MAIN,
    SCREEN_CONFIRM,
    SCREEN_BUSY,
    SCREEN_RESULT,
    SCREEN_ERROR,
} Screen;

typedef enum {
    INPUT_UP,
    INPUT_DOWN,
    INPUT_LEFT,
    INPUT_RIGHT,
    INPUT_ACCEPT,
    INPUT_BACK,
    INPUT_REFRESH,
    INPUT_EXIT,
} Input;

typedef struct {
    Screen screen;
    bool ready;
    bool busy;
    Pair current;
    Pair target;
    int focus;
    int language_index;
    int language_scroll;
    int region_index;
    uint32_t protocol;
    char status[128];
    char error[512];
    char result_title[96];
    char result_detail[1024];
    bool result_ok;
} AppState;

struct Settings;

typedef struct {
    struct Settings *settings;
    AppState state;
} App;

void app_init(App *app, struct Settings *settings);
void app_refresh(App *app);
void app_handle(App *app, Input input);
void app_shutdown(App *app);
