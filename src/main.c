#include "app.h"
#include "settings.h"
#include "ui.h"

#include <stdio.h>
#include <switch.h>

static bool start_display(Framebuffer *fb) {
    NWindow *window = nwindowGetDefault();
    if (R_FAILED(nwindowSetDimensions(window, 1280, 720))) return false;
    if (R_FAILED(framebufferCreate(fb, window, 1280, 720, PIXEL_FORMAT_RGBA_8888, 2)))
        return false;
    return R_SUCCEEDED(framebufferMakeLinear(fb));
}

static void fallback(const char *title, const char *detail) {
    consoleInit(NULL);
    printf("%s\n\n%s\n\nPress + to exit.\n", title, detail);
    consoleUpdate(NULL);

    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    PadState pad;
    padInitializeDefault(&pad);
    while (appletMainLoop()) {
        padUpdate(&pad);
        if (padGetButtonsDown(&pad) & HidNpadButton_Plus) break;
        consoleUpdate(NULL);
    }
    consoleExit(NULL);
}

int main(void) {
    Framebuffer fb;
    if (!start_display(&fb)) {
        fallback("Display initialization failed", "No settings were changed.");
        return 1;
    }

    Ui ui;
    char error[192] = {0};
    if (!ui_open(&ui, error, sizeof(error))) {
        framebufferClose(&fb);
        fallback("Font initialization failed", error);
        return 1;
    }

    Settings settings;
    settings_init(&settings);
    App app;
    app_init(&app, &settings);
    app_refresh(&app);

    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    PadState pad;
    padInitializeDefault(&pad);

    while (appletMainLoop()) {
        padUpdate(&pad);
        const u64 down = padGetButtonsDown(&pad);
        if (down & HidNpadButton_Plus) break;
        if (down & HidNpadButton_Up) app_handle(&app, INPUT_UP);
        else if (down & HidNpadButton_Down) app_handle(&app, INPUT_DOWN);
        else if (down & HidNpadButton_Left) app_handle(&app, INPUT_LEFT);
        else if (down & HidNpadButton_Right) app_handle(&app, INPUT_RIGHT);
        else if (down & HidNpadButton_A) app_handle(&app, INPUT_ACCEPT);
        else if (down & HidNpadButton_B) app_handle(&app, INPUT_BACK);
        else if (down & HidNpadButton_Y) app_handle(&app, INPUT_REFRESH);

        u32 stride = 0;
        uint32_t *pixels = (uint32_t *)framebufferBegin(&fb, &stride);
        if (pixels) {
            Canvas canvas = {pixels, 1280, 720, (int)(stride / sizeof(uint32_t))};
            ui_render(&ui, &canvas, &app.state);
            framebufferEnd(&fb);
        }
    }

    app_shutdown(&app);
    ui_close(&ui);
    framebufferClose(&fb);
    return 0;
}
