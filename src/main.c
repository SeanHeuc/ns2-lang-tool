#include "app.h"
#include "settings.h"
#include "ui.h"

#include <stdio.h>
#include <string.h>
#include <switch.h>
#include <sys/stat.h>

static void boot_log(const char *text) {
    mkdir("sdmc:/switch", 0700);
    mkdir("sdmc:/switch/ns2-lang-tool", 0700);
    FILE *file = fopen("sdmc:/switch/ns2-lang-tool/startup.log", "a");
    if (!file) return;
    fprintf(file, "%s\n", text);
    fclose(file);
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
    char line[96];
    snprintf(line, sizeof(line), "try display %ux%u x%u", (unsigned)width,
             (unsigned)height, (unsigned)buffers);
    boot_log(line);

    NWindow *window = nwindowGetDefault();
    if (R_FAILED(nwindowSetDimensions(window, width, height))) {
        boot_log("  nwindowSetDimensions failed");
        return false;
    }
    memset(fb, 0, sizeof(*fb));
    if (R_FAILED(framebufferCreate(fb, window, width, height,
                                   PIXEL_FORMAT_RGBA_8888, buffers))) {
        boot_log("  framebufferCreate failed");
        return false;
    }
    if (R_FAILED(framebufferMakeLinear(fb))) {
        boot_log("  framebufferMakeLinear failed");
        framebufferClose(fb);
        return false;
    }
    boot_log("  display ok");
    return true;
}

static bool start_display(Framebuffer *fb, u32 *out_width, u32 *out_height) {
    display_size(out_width, out_height);
    char line[96];
    snprintf(line, sizeof(line), "display target %ux%u", (unsigned)*out_width,
             (unsigned)*out_height);
    boot_log(line);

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
    boot_log("main start");

    // Open pl:u and the embedded logo before the framebuffer. The 1080p
    // shadow buffer is several megabytes, and font mapping should not have to
    // compete with it for the applet heap.
    boot_log("ui_open begin");
    Ui ui;
    char error[192] = {0};
    if (!ui_open(&ui, error, sizeof(error))) {
        boot_log("ui_open failed");
        fallback("Font initialization failed", error);
        return 1;
    }
    boot_log("ui_open ok");

    Framebuffer fb;
    u32 fb_width = 1920, fb_height = 1080;
    if (!start_display(&fb, &fb_width, &fb_height)) {
        boot_log("display init failed");
        ui_close(&ui);
        fallback("Display initialization failed", "No settings were changed.");
        return 1;
    }
    char line[96];
    snprintf(line, sizeof(line), "display chosen %ux%u", (unsigned)fb_width,
             (unsigned)fb_height);
    boot_log(line);

    boot_log("settings begin");
    Settings settings;
    settings_init(&settings);
    App app;
    app_init(&app, &settings);
    app_refresh(&app);
    boot_log("settings done");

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
            static bool first_render = true;
            if (first_render) boot_log("first render begin");
            u32 stride = 0;
            uint32_t *pixels = (uint32_t *)framebufferBegin(&fb, &stride);
            if (pixels) {
                Canvas canvas = {pixels, (int)fb_width, (int)fb_height,
                                 (int)(stride / sizeof(uint32_t))};
                ui_render(&ui, &canvas, &app.state);
                framebufferEnd(&fb);
                dirty = false;
                if (first_render) {
                    boot_log("first render ok");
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
