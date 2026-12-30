#include "app.h"
#include "debug.h"
#include "settings.h"
#include "ui.h"

#include <stdio.h>
#include <string.h>
#include <switch.h>

static Input stick_direction(const PadState *pad) {
    const HidAnalogStickState l = padGetStickPos(pad, 0);
    const HidAnalogStickState r = padGetStickPos(pad, 1);
    const s32 lmag = (l.x < 0 ? -l.x : l.x) + (l.y < 0 ? -l.y : l.y);
    const s32 rmag = (r.x < 0 ? -r.x : r.x) + (r.y < 0 ? -r.y : r.y);
    const HidAnalogStickState s = lmag >= rmag ? l : r;
    const s32 ax = s.x < 0 ? -s.x : s.x;
    const s32 ay = s.y < 0 ? -s.y : s.y;
    const s32 deadzone = 10000;
    if (ax < deadzone && ay < deadzone) return (Input)-1;
    if (ax > ay) return s.x > 0 ? INPUT_RIGHT : INPUT_LEFT;
    return s.y > 0 ? INPUT_UP : INPUT_DOWN;
}

static Input nav_direction(const PadState *pad, u64 down) {
    const u64 held = padGetButtons(pad);
    const u64 mask = HidNpadButton_Up | HidNpadButton_Down |
                     HidNpadButton_Left | HidNpadButton_Right;
    if (held & mask) {
        const u64 fresh = down & mask;
        const u64 pick = fresh ? fresh : held;
        if (pick & HidNpadButton_Up) return INPUT_UP;
        if (pick & HidNpadButton_Down) return INPUT_DOWN;
        if (pick & HidNpadButton_Left) return INPUT_LEFT;
        return INPUT_RIGHT;
    }
    return stick_direction(pad);
}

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

    // Render at the display's native size up to 1440p. A 4K output falls
    // back to 1080p so the compositor scales by an integer 2x.
    if (*width > 2560 || *height > 1440) {
        *width = 1920;
        *height = 1080;
    }
}

static bool try_display(Framebuffer *fb, u32 width, u32 height, u32 buffers) {
    debug_log("try display %ux%u x%u", (unsigned)width, (unsigned)height,
              (unsigned)buffers);

    NWindow *window = nwindowGetDefault();
    if (R_FAILED(nwindowSetDimensions(window, width, height))) {
        debug_log("  nwindowSetDimensions failed");
        return false;
    }
    memset(fb, 0, sizeof(*fb));
    if (R_FAILED(framebufferCreate(fb, window, width, height,
                                   PIXEL_FORMAT_RGBA_8888, buffers))) {
        debug_log("  framebufferCreate failed");
        return false;
    }
    if (R_FAILED(framebufferMakeLinear(fb))) {
        debug_log("  framebufferMakeLinear failed");
        framebufferClose(fb);
        return false;
    }
    debug_log("  display ok");
    return true;
}

static bool start_display(Framebuffer *fb, u32 *out_width, u32 *out_height) {
    display_size(out_width, out_height);
    debug_log("display target %ux%u", (unsigned)*out_width, (unsigned)*out_height);

    // Two images are required: with one image the display keeps the only
    // presented image, so the next framebufferBegin waits for a release that
    // never comes and libounce aborts with a fatal error.
    if (try_display(fb, *out_width, *out_height, 2))
        return true;
    if (*out_width != 1920 || *out_height != 1080) {
        if (try_display(fb, 1920, 1080, 2)) {
            *out_width = 1920;
            *out_height = 1080;
            return true;
        }
    }
    if (*out_width != 1280 || *out_height != 720) {
        if (try_display(fb, 1280, 720, 2)) {
            *out_width = 1280;
            *out_height = 720;
            return true;
        }
    }
    return false;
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
    debug_log("main start");

    // Open pl:u and the embedded logo before the framebuffer. The 1080p
    // shadow buffer is several megabytes, and font mapping should not have to
    // compete with it for the applet heap.
    debug_log("ui_open begin");
    Ui ui;
    char error[192] = {0};
    if (!ui_open(&ui, error, sizeof(error))) {
        debug_log("ui_open failed");
        fallback("Font initialization failed", error);
        return 1;
    }
    debug_log("ui_open ok");

    Framebuffer fb;
    u32 fb_width = 1920, fb_height = 1080;
    if (!start_display(&fb, &fb_width, &fb_height)) {
        debug_log("display init failed");
        ui_close(&ui);
        fallback("Display initialization failed", "No settings were changed.");
        return 1;
    }
    debug_log("display chosen %ux%u", (unsigned)fb_width, (unsigned)fb_height);

    debug_log("settings begin");
    Settings settings;
    settings_init(&settings);
    App app;
    app_init(&app, &settings);
    app_refresh(&app);
    debug_log("settings done");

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
    Input nav_dir = (Input)-1;
    u64 nav_next = 0;
    const u64 tick_freq = armGetSystemTickFreq()
                              ? armGetSystemTickFreq() : 19200000ULL;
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

        bool handled = false;
        if (down & HidNpadButton_A) {
            app_handle(&app, INPUT_ACCEPT);
            handled = true;
        } else if (down & HidNpadButton_B) {
            app_handle(&app, INPUT_BACK);
            handled = true;
        } else if (down & HidNpadButton_Y) {
            app_handle(&app, INPUT_REFRESH);
            handled = true;
        } else if (down & HidNpadButton_X) {
            app_handle(&app, INPUT_AUTO);
            handled = true;
        } else if (down & (HidNpadButton_L | HidNpadButton_ZL)) {
            app_handle(&app, INPUT_LEFT);
            handled = true;
        } else if (down & (HidNpadButton_R | HidNpadButton_ZR)) {
            app_handle(&app, INPUT_RIGHT);
            handled = true;
        } else if (down & (HidNpadButton_Up | HidNpadButton_Down |
                           HidNpadButton_Left | HidNpadButton_Right)) {
            const Input dir = nav_direction(&pad, down);
            app_handle(&app, dir);
            nav_dir = dir;
            nav_next = svcGetSystemTick() + tick_freq * 350 / 1000;
            handled = true;
        }

        // Long-press auto-repeat for D-pad and both analog sticks, matching
        // NX2-Courier's feel (350 ms initial delay, 100 ms repeat).
        if (!handled) {
            const Input dir = nav_direction(&pad, down);
            const u64 now = svcGetSystemTick();
            if (dir != nav_dir) {
                nav_dir = dir;
                if (dir != (Input)-1) {
                    app_handle(&app, dir);
                    nav_next = now + tick_freq * 350 / 1000;
                    handled = true;
                }
            } else if (dir != (Input)-1 && now >= nav_next) {
                app_handle(&app, dir);
                nav_next = now + tick_freq * 100 / 1000;
                handled = true;
            }
        }

        if (handled) dirty = true;

        if (dirty) {
            static bool first_render = true;
            if (first_render) debug_log("first render begin");
            u32 stride = 0;
            uint32_t *pixels = (uint32_t *)framebufferBegin(&fb, &stride);
            if (pixels) {
                Canvas canvas = {pixels, (int)fb_width, (int)fb_height,
                                 (int)(stride / sizeof(uint32_t))};
                ui_render(&ui, &canvas, &app.state);
                framebufferEnd(&fb);
                dirty = false;
                if (first_render) {
                    debug_log("first render ok");
                    first_render = false;
                }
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
