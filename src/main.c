#include "app.h"
#include "settings.h"
#include "ui.h"

#include <stdio.h>
#include <switch.h>

static void display_size(u32 *width, u32 *height) {
    s32 display_w = 0, display_h = 0;
    if (R_SUCCEEDED(appletGetDefaultDisplayResolution(&display_w, &display_h)) &&
        display_w > 0 && display_h > 0) {
        *width = (u32)display_w;
        *height = (u32)display_h;
    } else {
        u32 window_w = 0, window_h = 0;
        if (R_SUCCEEDED(nwindowGetDimensions(nwindowGetDefault(), &window_w, &window_h)) &&
            window_w && window_h) {
            *width = window_w;
            *height = window_h;
        } else {
            *width = 1920;
            *height = 1080;
        }
    }

    // The CPU renderer caps at 1080p. Handheld is native; a 4K TV gets a clean
    // 2x scale from the compositor instead of a blurry 720p upscale.
    if (*width > 1920 || *height > 1080) {
        *width = 1920;
        *height = 1080;
    }
}

static bool start_display(Framebuffer *fb, u32 *out_width, u32 *out_height) {
    NWindow *window = nwindowGetDefault();
    display_size(out_width, out_height);

    if (R_FAILED(nwindowSetDimensions(window, *out_width, *out_height)))
        return false;
    if (R_FAILED(framebufferCreate(fb, window, *out_width, *out_height,
                                   PIXEL_FORMAT_RGBA_8888, 2)))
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
    u32 fb_width = 1920, fb_height = 1080;
    if (!start_display(&fb, &fb_width, &fb_height)) {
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

    Event resolution_event;
    const bool have_resolution_event =
        R_SUCCEEDED(appletGetDefaultDisplayResolutionChangeEvent(&resolution_event));
    if (have_resolution_event) eventClear(&resolution_event);

    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    PadState pad;
    padInitializeDefault(&pad);

    bool dirty = true;
    bool display_ok = true;
    bool fb_open = true;
    while (appletMainLoop()) {
        if (have_resolution_event && R_SUCCEEDED(eventWait(&resolution_event, 0))) {
            u32 new_width = 0, new_height = 0;
            display_size(&new_width, &new_height);
            if (new_width != fb_width || new_height != fb_height) {
                framebufferClose(&fb);
                fb_open = false;
                if (!start_display(&fb, &fb_width, &fb_height)) {
                    display_ok = false;
                    break;
                }
                fb_open = true;
                dirty = true;
            }
        }

        padUpdate(&pad);
        const u64 down = padGetButtonsDown(&pad);
        if (down & HidNpadButton_Plus) break;

        if (down & HidNpadButton_Up) {
            app_handle(&app, INPUT_UP);
            dirty = true;
        } else if (down & HidNpadButton_Down) {
            app_handle(&app, INPUT_DOWN);
            dirty = true;
        } else if (down & HidNpadButton_Left) {
            app_handle(&app, INPUT_LEFT);
            dirty = true;
        } else if (down & HidNpadButton_Right) {
            app_handle(&app, INPUT_RIGHT);
            dirty = true;
        } else if (down & HidNpadButton_A) {
            app_handle(&app, INPUT_ACCEPT);
            dirty = true;
        } else if (down & HidNpadButton_B) {
            app_handle(&app, INPUT_BACK);
            dirty = true;
        } else if (down & HidNpadButton_Y) {
            app_handle(&app, INPUT_REFRESH);
            dirty = true;
        }

        if (dirty) {
            u32 stride = 0;
            uint32_t *pixels = (uint32_t *)framebufferBegin(&fb, &stride);
            if (pixels) {
                Canvas canvas = {pixels, (int)fb_width, (int)fb_height,
                                 (int)(stride / sizeof(uint32_t))};
                ui_render(&ui, &canvas, &app.state);
                framebufferEnd(&fb);
                dirty = false;
            } else {
                svcSleepThread(4000000);
            }
        } else {
            svcSleepThread(8000000);
        }
    }

    if (have_resolution_event) eventClose(&resolution_event);
    app_shutdown(&app);
    ui_close(&ui);
    if (fb_open) framebufferClose(&fb);

    if (!display_ok)
        fallback("Display reinitialization failed", "No settings were changed.");
    return display_ok ? 0 : 1;
}
