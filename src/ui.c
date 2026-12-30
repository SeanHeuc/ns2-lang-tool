#include "ui.h"
#include "debug.h"
#include "logo_rgba.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#define COL_BG_TOP rgba(7, 11, 21, 255)
#define COL_BG_BOTTOM rgba(12, 21, 38, 255)
#define COL_HEADER rgba(12, 20, 34, 255)
#define COL_FOOTER rgba(9, 15, 27, 255)
#define COL_PANEL rgba(17, 27, 45, 255)
#define COL_PANEL2 rgba(23, 36, 58, 255)
#define COL_BORDER rgba(38, 55, 80, 255)
#define COL_FOCUS rgba(56, 151, 210, 255)
#define COL_FOCUS2 rgba(128, 108, 224, 255)
#define COL_TEXT rgba(234, 242, 255, 255)
#define COL_SOFT rgba(205, 219, 238, 255)
#define COL_MUTED rgba(139, 157, 184, 255)
#define COL_DIM rgba(96, 114, 140, 255)
#define COL_CYAN rgba(76, 193, 255, 255)
#define COL_PURPLE rgba(150, 124, 255, 255)
#define COL_GREEN rgba(74, 214, 158, 255)
#define COL_RED rgba(255, 110, 125, 255)
#define COL_YELLOW rgba(255, 198, 92, 255)

static uint32_t lerp_color(uint32_t a, uint32_t b, int t) {
    const int inv = 255 - t;
    const int r = ((int)(a & 255) * inv + (int)(b & 255) * t) / 255;
    const int g = ((int)((a >> 8) & 255) * inv + (int)((b >> 8) & 255) * t) / 255;
    const int bl = ((int)((a >> 16) & 255) * inv + (int)((b >> 16) & 255) * t) / 255;
    return rgba(r, g, bl, 255);
}

static void fill_gradient(Canvas *canvas, uint32_t top, uint32_t bottom) {
    for (int y = 0; y < canvas->height; ++y) {
        const int t = canvas->height > 1 ? y * 255 / (canvas->height - 1) : 0;
        const uint32_t color = lerp_color(top, bottom, t);
        for (int x = 0; x < canvas->width; ++x)
            canvas->pixels[y * canvas->stride + x] = color;
    }
}

static float g_scale = 1.0f;
static int g_off_x = 0;
static int g_off_y = 0;

static int sx(int value) { return g_off_x + (int)lroundf((float)value * g_scale); }
static int sy(int value) { return g_off_y + (int)lroundf((float)value * g_scale); }

static uint32_t blend_color(uint32_t dst, uint32_t color, unsigned alpha) {
    const unsigned inv = 255 - alpha;
    const unsigned r = (((color >> 0) & 255) * alpha + ((dst >> 0) & 255) * inv) / 255;
    const unsigned g = (((color >> 8) & 255) * alpha + ((dst >> 8) & 255) * inv) / 255;
    const unsigned b = (((color >> 16) & 255) * alpha + ((dst >> 16) & 255) * inv) / 255;
    return 0xff000000U | (b << 16) | (g << 8) | r;
}

static void blend_px(Canvas *canvas, int x, int y, uint32_t color, unsigned alpha) {
    if (x < 0 || x >= canvas->width || y < 0 || y >= canvas->height || !alpha) return;
    uint32_t *dst = &canvas->pixels[y * canvas->stride + x];
    *dst = blend_color(*dst, color, alpha);
}

static void rect_px(Canvas *canvas, int x, int y, int w, int h, uint32_t color) {
    const int left = x < 0 ? 0 : x;
    const int right = x + w > canvas->width ? canvas->width : x + w;
    const int top = y < 0 ? 0 : y;
    const int bottom = y + h > canvas->height ? canvas->height : y + h;
    if (right <= left) return;
    for (int row = top; row < bottom; ++row)
        for (int col = left; col < right; ++col)
            canvas->pixels[row * canvas->stride + col] = color;
}

static void round_rect_px(Canvas *canvas, int x, int y, int w, int h,
                          int radius, uint32_t color) {
    if (w <= 0 || h <= 0) return;
    if (radius > w / 2) radius = w / 2;
    if (radius > h / 2) radius = h / 2;
    if (radius <= 0) {
        rect_px(canvas, x, y, w, h, color);
        return;
    }

    const int left = x < 0 ? 0 : x;
    const int right = x + w > canvas->width ? canvas->width : x + w;
    const int top = y < 0 ? 0 : y;
    const int bottom = y + h > canvas->height ? canvas->height : y + h;
    const float hw = (float)w * 0.5f;
    const float hh = (float)h * 0.5f;
    const float r = (float)radius;
    const float cx = (float)x + hw;
    const float cy = (float)y + hh;
    const bool has_middle = h > radius * 2;
    if (has_middle)
        rect_px(canvas, x, y + radius, w, h - radius * 2, color);

    for (int py = top; py < bottom; ++py) {
        if (has_middle && py >= y + radius && py < y + h - radius) continue;
        const float qy = fabsf(((float)py + 0.5f) - cy) - (hh - r);
        for (int px = left; px < right; ++px) {
            const float qx = fabsf(((float)px + 0.5f) - cx) - (hw - r);
            float sd;
            if (qx <= 0.0f && qy <= 0.0f) {
                sd = (qx > qy ? qx : qy) - r;
            } else {
                const float ax = qx > 0.0f ? qx : 0.0f;
                const float ay = qy > 0.0f ? qy : 0.0f;
                const float outside = sqrtf(ax * ax + ay * ay);
                const float inside = fminf(qx > qy ? qx : qy, 0.0f);
                sd = outside + inside - r;
            }
            const float coverage = 0.5f - sd;
            if (coverage <= 0.0f) continue;
            if (coverage >= 1.0f)
                canvas->pixels[py * canvas->stride + px] = color;
            else
                blend_px(canvas, px, py, color, (unsigned)(coverage * 255.0f));
        }
    }
}

static void rect(Canvas *canvas, int x, int y, int w, int h, uint32_t color) {
    const int px = sx(x);
    const int py = sy(y);
    rect_px(canvas, px, py, sx(x + w) - px, sy(y + h) - py, color);
}

static void round_rect(Canvas *canvas, int x, int y, int w, int h,
                       int radius, uint32_t color) {
    const int px = sx(x);
    const int py = sy(y);
    const int pr = (int)lroundf((float)radius * g_scale);
    round_rect_px(canvas, px, py, sx(x + w) - px, sy(y + h) - py, pr, color);
}

static void card(Canvas *canvas, int x, int y, int w, int h, uint32_t border) {
    round_rect(canvas, x, y, w, h, 16, border);
    round_rect(canvas, x + 1, y + 1, w - 2, h - 2, 15, COL_PANEL);
}

static void pill(Canvas *canvas, int x, int y, int w, int h, uint32_t color) {
    round_rect(canvas, x, y, w, h, h / 2, color);
}

static void dot(Canvas *canvas, int x, int y, int size, uint32_t color) {
    round_rect(canvas, x, y, size, size, size / 2, color);
}

static int footer_item(Ui *ui, Canvas *canvas, int x, int y, const char *key,
                       const char *label, uint32_t accent);

static void arrow_right(Canvas *canvas, int x, int cy, uint32_t color) {
    rect(canvas, x, cy - 1, 22, 2, color);
    for (int i = 0; i < 7; ++i)
        rect(canvas, x + 22 + i, cy - (6 - i), 1, (6 - i) * 2 + 1, color);
}

static void dim(Canvas *canvas) {
    for (int y = 0; y < canvas->height; ++y) {
        for (int x = 0; x < canvas->width; ++x) {
            uint32_t *p = &canvas->pixels[y * canvas->stride + x];
            const unsigned r = ((*p >> 0) & 255) * 42 / 100;
            const unsigned g = ((*p >> 8) & 255) * 42 / 100;
            const unsigned b = ((*p >> 16) & 255) * 42 / 100;
            *p = rgba((int)r, (int)g, (int)b, 255);
        }
    }
}

static const char *language_native(Ui *ui, const char *code) {
    for (int i = 0; i < LANGUAGE_COUNT; ++i) {
        if (strcmp(code, kLanguages[i].code) != 0) continue;
        if (font_has_glyphs(&ui->font, kLanguages[i].native)) return kLanguages[i].native;
        return kLanguages[i].name;
    }
    return code[0] ? code : "Unknown";
}

static const char *language_full(const char *code) {
    for (int i = 0; i < LANGUAGE_COUNT; ++i)
        if (strcmp(code, kLanguages[i].code) == 0) return kLanguages[i].name;
    return code[0] ? code : "Unknown";
}

static const char *region_name(uint32_t value) {
    for (int i = 0; i < REGION_COUNT; ++i)
        if (kRegions[i].value == value) return kRegions[i].name;
    return "Unknown region";
}

static int text_center_y(Ui *ui, int top, int height, int size, const char *text) {
    int text_top = 0, text_height = size;
    font_text_bounds(&ui->font, text, size, &text_top, &text_height);
    return top + (height - text_height) / 2 - text_top;
}

static void text_right(Ui *ui, Canvas *canvas, int right, int y, const char *text,
                       int size, uint32_t color, bool bold) {
    font_draw(&ui->font, canvas, right - font_width(&ui->font, text, size), y,
              text, size, color, 0, bold);
}

static void composite_premul_px(Canvas *canvas, int x, int y,
                                unsigned r, unsigned g, unsigned b, unsigned alpha) {
    if (x < 0 || x >= canvas->width || y < 0 || y >= canvas->height || !alpha) return;
    uint32_t *dst = &canvas->pixels[y * canvas->stride + x];
    const unsigned inv = 255 - alpha;
    unsigned dr = (((*dst >> 0) & 255) * inv + 127) / 255;
    unsigned dg = (((*dst >> 8) & 255) * inv + 127) / 255;
    unsigned db = (((*dst >> 16) & 255) * inv + 127) / 255;
    dr += r; dg += g; db += b;
    if (dr > 255) dr = 255;
    if (dg > 255) dg = 255;
    if (db > 255) db = 255;
    *dst = rgba((int)dr, (int)dg, (int)db, 255);
}

static void draw_image(Canvas *canvas, const Image *image, int x, int y, int w, int h) {
    if (!image || !image->pixels || image->width <= 0 || image->height <= 0 || w <= 0 || h <= 0)
        return;

    const int px = sx(x), py = sy(y);
    const int pw = sx(x + w) - px;
    const int ph = sy(y + h) - py;
    if (pw <= 0 || ph <= 0) return;

    for (int dy = 0; dy < ph; ++dy) {
        const float v = ((float)dy + 0.5f) * (float)image->height / (float)ph - 0.5f;
        int y0 = (int)floorf(v);
        float fy = v - (float)y0;
        if (y0 < 0) { y0 = 0; fy = 0.0f; }
        int y1 = y0 + 1;
        if (y1 >= image->height) { y1 = image->height - 1; fy = 0.0f; }

        for (int dx = 0; dx < pw; ++dx) {
            const float u = ((float)dx + 0.5f) * (float)image->width / (float)pw - 0.5f;
            int x0 = (int)floorf(u);
            float fx = u - (float)x0;
            if (x0 < 0) { x0 = 0; fx = 0.0f; }
            int x1 = x0 + 1;
            if (x1 >= image->width) { x1 = image->width - 1; fx = 0.0f; }

            const uint32_t p00 = image->pixels[y0 * image->width + x0];
            const uint32_t p10 = image->pixels[y0 * image->width + x1];
            const uint32_t p01 = image->pixels[y1 * image->width + x0];
            const uint32_t p11 = image->pixels[y1 * image->width + x1];
            const float w00 = (1.0f - fx) * (1.0f - fy);
            const float w10 = fx * (1.0f - fy);
            const float w01 = (1.0f - fx) * fy;
            const float w11 = fx * fy;

            const float alpha = ((p00 >> 24) & 255) * w00 + ((p10 >> 24) & 255) * w10 +
                                ((p01 >> 24) & 255) * w01 + ((p11 >> 24) & 255) * w11;
            if (alpha <= 0.5f) continue;
            const float r = ((p00 >> 0) & 255) * w00 + ((p10 >> 0) & 255) * w10 +
                            ((p01 >> 0) & 255) * w01 + ((p11 >> 0) & 255) * w11;
            const float g = ((p00 >> 8) & 255) * w00 + ((p10 >> 8) & 255) * w10 +
                            ((p01 >> 8) & 255) * w01 + ((p11 >> 8) & 255) * w11;
            const float b = ((p00 >> 16) & 255) * w00 + ((p10 >> 16) & 255) * w10 +
                            ((p01 >> 16) & 255) * w01 + ((p11 >> 16) & 255) * w11;
            composite_premul_px(canvas, px + dx, py + dy,
                                (unsigned)(r + 0.5f), (unsigned)(g + 0.5f),
                                (unsigned)(b + 0.5f), (unsigned)(alpha + 0.5f));
        }
    }
}

static void draw_header(Ui *ui, Canvas *canvas, const AppState *state) {
    rect(canvas, 0, 0, 640, 3, COL_CYAN);
    rect(canvas, 640, 0, 640, 3, COL_PURPLE);
    rect(canvas, 0, 3, 1280, 89, COL_HEADER);
    rect(canvas, 0, 92, 1280, 1, COL_BORDER);

    draw_image(canvas, &ui->logo, 32, 10, 72, 72);

    font_draw(&ui->font, canvas, 116, 20, "NS2 Language Tool", 30, COL_TEXT, 0, true);
    font_draw(&ui->font, canvas, 116, 59, "System language & region", 12, COL_MUTED, 0, false);

    const int hen_w = 116, version_w = 128;
    const int version_x = 1280 - 40 - version_w;
    const int hen_x = version_x - 12 - hen_w;

    const bool auto_on = auto_lang_info_enabled(&state->auto_info);
    char auto_label[128];
    if (auto_on) {
        snprintf(auto_label, sizeof(auto_label), "Set Lang on KaiHEN boot: %s",
                 language_native(ui, state->auto_info.saved.language));
    } else {
        snprintf(auto_label, sizeof(auto_label), "Set Lang on KaiHEN boot: OFF");
    }
    const int auto_text_w = font_width(&ui->font, auto_label, 11);
    const int auto_pill_w = auto_text_w + 36;
    const int auto_pill_x = hen_x - 12 - auto_pill_w;
    pill(canvas, auto_pill_x, 28, auto_pill_w, 28,
         auto_on ? rgba(28, 43, 66, 255) : rgba(22, 32, 50, 255));
    dot(canvas, auto_pill_x + 12, 39, 6, auto_on ? COL_GREEN : COL_DIM);
    font_draw(&ui->font, canvas, auto_pill_x + 24,
              text_center_y(ui, 28, 28, 11, auto_label), auto_label, 11,
              auto_on ? COL_GREEN : COL_MUTED, 0, false);
    pill(canvas, hen_x, 28, hen_w, 28, rgba(28, 43, 66, 255));
    dot(canvas, hen_x + 12, 39, 6, state->protocol ? COL_GREEN : COL_RED);
    char hen[24];
    if (state->protocol) snprintf(hen, sizeof(hen), "HEN %u", (unsigned)state->protocol);
    else snprintf(hen, sizeof(hen), "HEN --");
    font_draw(&ui->font, canvas, hen_x + 25, text_center_y(ui, 28, 28, 12, hen),
              hen, 12, COL_MUTED, 0, false);

    pill(canvas, version_x, 28, version_w, 28, rgba(28, 48, 76, 255));
    const char *version_str = "1.2.0 beta";
    const int version_text_w = font_width(&ui->font, version_str, 12);
    font_draw(&ui->font, canvas, version_x + (version_w - version_text_w) / 2,
              text_center_y(ui, 28, 28, 12, version_str), version_str, 12, COL_CYAN, 0, false);
}

static const char *region_detail(uint32_t value) {
    for (int i = 0; i < REGION_COUNT; ++i)
        if (kRegions[i].value == value) return kRegions[i].detail;
    return "";
}

static const char *region_display_name(Ui *ui, uint32_t value, const char *language) {
    const char *localized = region_localized(value, language);
    if (localized && localized[0] && font_has_glyphs(&ui->font, localized))
        return localized;
    return region_name(value);
}

static void region_text(Ui *ui, uint32_t value, const char *language, char *out, size_t size) {
    snprintf(out, size, "%s", region_display_name(ui, value, language));
}

static void draw_summary(Ui *ui, Canvas *canvas, const AppState *state) {
    const int x = 40, y = 112, w = 292, h = 526;
    card(canvas, x, y, w, h, COL_BORDER);
    char line[160];

    font_draw(&ui->font, canvas, x + 20, y + 18, "CURRENT", 11, COL_MUTED, 0, false);
    font_draw(&ui->font, canvas, x + 20, y + 40, "LANGUAGE", 10, COL_MUTED, 0, false);
    font_draw(&ui->font, canvas, x + 20, y + 56, language_native(ui, state->current.language),
              20, COL_TEXT, w - 40, true);
    snprintf(line, sizeof(line), "%s  ·  %s",
             language_full(state->current.language), state->current.language);
    font_draw(&ui->font, canvas, x + 20, y + 88, line, 11, COL_MUTED, w - 40, false);

    font_draw(&ui->font, canvas, x + 20, y + 112, "REGION", 10, COL_MUTED, 0, false);
    dot(canvas, x + 20, y + 134, 7, COL_MUTED);
    {
        const char *localized = region_display_name(ui, state->current.region, state->current.language);
        const char *english = region_name(state->current.region);
        const char *second = strcmp(localized, english) == 0 ? region_detail(state->current.region) : english;
        font_draw(&ui->font, canvas, x + 34, y + 128, localized, 14, COL_SOFT, w - 54, false);
        font_draw(&ui->font, canvas, x + 34, y + 150, second, 11, COL_MUTED, w - 54, false);
    }

    rect(canvas, x + 20, y + 174, w - 40, 1, COL_BORDER);

    font_draw(&ui->font, canvas, x + 20, y + 186, "TARGET", 11, COL_CYAN, 0, false);
    font_draw(&ui->font, canvas, x + 20, y + 208, "LANGUAGE", 10, COL_MUTED, 0, false);
    font_draw(&ui->font, canvas, x + 20, y + 224, language_native(ui, state->target.language),
              20, COL_TEXT, w - 40, true);
    snprintf(line, sizeof(line), "%s  ·  %s",
             language_full(state->target.language), state->target.language);
    font_draw(&ui->font, canvas, x + 20, y + 256, line, 11, COL_MUTED, w - 40, false);

    font_draw(&ui->font, canvas, x + 20, y + 280, "REGION", 10, COL_MUTED, 0, false);
    dot(canvas, x + 20, y + 302, 7, COL_PURPLE);
    {
        const char *localized = region_display_name(ui, state->target.region, state->target.language);
        const char *english = region_name(state->target.region);
        const char *second = strcmp(localized, english) == 0 ? region_detail(state->target.region) : english;
        font_draw(&ui->font, canvas, x + 34, y + 296, localized, 14, COL_SOFT, w - 54, false);
        font_draw(&ui->font, canvas, x + 34, y + 318, second, 11, COL_MUTED, w - 54, false);
    }

    const bool changed = state->target.region != state->current.region ||
                         strcmp(state->target.language, state->current.language) != 0;
    if (changed) {
        pill(canvas, x + 20, y + 336, 96, 26, rgba(28, 66, 88, 255));
        font_draw(&ui->font, canvas, x + 34,
                  text_center_y(ui, y + 336, 26, 10, "CHANGED"),
                  "CHANGED", 10, COL_CYAN, 0, false);
    } else {
        pill(canvas, x + 20, y + 336, 104, 26, rgba(32, 45, 64, 255));
        font_draw(&ui->font, canvas, x + 34,
                  text_center_y(ui, y + 336, 26, 10, "UNCHANGED"),
                  "UNCHANGED", 10, COL_MUTED, 0, false);
    }

    static const char notes[][40] = {
        "Each region has a default language.",
        "If the current language is not",
        "supported, the region's default",
        "language is used.",
        "Japan: Japanese",
        "Americas: English (US)",
        "Europe: English (UK)",
        "Australia / NZ: English (UK)",
        "Southeast Asia: English (US)",
    };
    int ny = y + 366;
    for (size_t i = 0; i < sizeof(notes) / sizeof(notes[0]); ++i) {
        font_draw(&ui->font, canvas, x + 20, ny, notes[i], i < 4 ? 12 : 11,
                  COL_MUTED, w - 40, false);
        ny += i == 3 ? 20 : 15;
    }
}

static void draw_languages(Ui *ui, Canvas *canvas, const AppState *state) {
    const int x = 352, y = 112, w = 512, h = 526;
    const bool focus = state->focus == 0;
    card(canvas, x, y, w, h, focus ? COL_FOCUS : COL_BORDER);

    font_draw(&ui->font, canvas, x + 20, y + 18, "LANGUAGE", 11,
              focus ? COL_CYAN : COL_MUTED, 0, false);
    char count[24];
    snprintf(count, sizeof(count), "%d / %d", state->language_index + 1, LANGUAGE_COUNT);
    text_right(ui, canvas, x + w - 20, y + 18, count, 11, COL_DIM, false);
    font_draw(&ui->font, canvas, x + 20, y + 38, "Choose the system language", 11,
              COL_DIM, 0, false);

    const int list_y = y + 64;
    for (int row = 0; row < LANGUAGE_VISIBLE; ++row) {
        const int index = state->language_scroll + row;
        if (index >= LANGUAGE_COUNT) break;
        const int ry = list_y + row * 46;
        const bool selected = index == state->language_index;
        const bool current = strcmp(kLanguages[index].code, state->current.language) == 0;

        if (selected) {
            round_rect(canvas, x + 14, ry, w - 28, 42, 9,
                       focus ? rgba(27, 58, 88, 255) : rgba(26, 40, 62, 255));
            rect(canvas, x + 14, ry + 7, 3, 28, focus ? COL_CYAN : COL_MUTED);
        }

        const char *native = language_native(ui, kLanguages[index].code);
        font_draw(&ui->font, canvas, x + 28, text_center_y(ui, ry, 42, 18, native),
                  native, 18, selected ? COL_TEXT : COL_SOFT, w - 120, true);
        const int code_w = font_width(&ui->font, kLanguages[index].code, 11);
        const int code_x = x + w - 20 - code_w;
        font_draw(&ui->font, canvas, code_x,
                  text_center_y(ui, ry, 42, 11, kLanguages[index].code),
                  kLanguages[index].code, 11, selected ? COL_CYAN : COL_DIM, 0, false);
        if (current) dot(canvas, code_x - 14, ry + 18, 6, COL_GREEN);
    }

    if (LANGUAGE_COUNT > LANGUAGE_VISIBLE) {
        const int track_x = x + w - 8;
        const int track_y = list_y;
        const int track_h = LANGUAGE_VISIBLE * 46 - 4;
        round_rect(canvas, track_x, track_y, 3, track_h, 2, rgba(255, 255, 255, 18));
        const int thumb_h = track_h * LANGUAGE_VISIBLE / LANGUAGE_COUNT;
        const int travel = track_h - thumb_h;
        const int max_scroll = LANGUAGE_COUNT - LANGUAGE_VISIBLE;
        const int thumb_y = track_y + (max_scroll ? state->language_scroll * travel / max_scroll : 0);
        round_rect(canvas, track_x, thumb_y, 3, thumb_h, 2, rgba(120, 190, 235, 150));
    }

}

static void draw_regions(Ui *ui, Canvas *canvas, const AppState *state) {
    const int x = 884, y = 112, w = 356, h = 526;
    const bool focus = state->focus == 1;
    card(canvas, x, y, w, h, focus ? COL_FOCUS2 : COL_BORDER);

    font_draw(&ui->font, canvas, x + 20, y + 18, "REGION", 11,
              focus ? COL_PURPLE : COL_MUTED, 0, false);
    font_draw(&ui->font, canvas, x + 20, y + 38, "System region", 11,
              COL_DIM, 0, false);

    const int list_y = y + 64;
    for (int i = 0; i < REGION_COUNT; ++i) {
        const int ry = list_y + i * 72;
        const bool selected = i == state->region_index;
        const bool current = kRegions[i].value == state->current.region;

        if (selected) {
            round_rect(canvas, x + 14, ry, w - 28, 64, 10,
                       focus ? rgba(46, 40, 78, 255) : rgba(31, 38, 60, 255));
            rect(canvas, x + 14, ry + 10, 3, 44, focus ? COL_PURPLE : COL_MUTED);
        }

        int name_top = 0, name_h = 16, detail_top = 0, detail_h = 11;
        font_text_bounds(&ui->font, kRegions[i].name, 16, &name_top, &name_h);
        font_text_bounds(&ui->font, kRegions[i].detail, 11, &detail_top, &detail_h);
        const int gap = 2;
        const int block_top = ry + (64 - (name_h + gap + detail_h)) / 2;
        font_draw(&ui->font, canvas, x + 28, block_top - name_top, kRegions[i].name, 16,
                  selected ? COL_TEXT : COL_SOFT, w - 76, true);
        font_draw(&ui->font, canvas, x + 28,
                  block_top + name_h + gap - detail_top, kRegions[i].detail, 11,
                  selected ? COL_PURPLE : COL_DIM, w - 76, false);
        if (current) dot(canvas, x + w - 28, ry + 28, 7, COL_GREEN);
    }

}

static void draw_main(Ui *ui, Canvas *canvas, const AppState *state) {
    draw_summary(ui, canvas, state);
    draw_languages(ui, canvas, state);
    draw_regions(ui, canvas, state);
}

static void draw_confirm(Ui *ui, Canvas *canvas, const AppState *state) {
    dim(canvas);
    const int w = 780, h = 400;
    const int x = (1280 - w) / 2, y = 150;
    card(canvas, x, y, w, h, COL_FOCUS);
    rect(canvas, x + 18, y + 1, w - 36, 2, COL_CYAN);

    font_draw(&ui->font, canvas, x + 32, y + 22, "Apply these settings?", 24, COL_TEXT, 0, true);
    font_draw(&ui->font, canvas, x + 32, y + 58,
              "The settings service will be written directly.", 12, COL_MUTED, 0, false);

    const int box_y = y + 96, box_w = 330, box_h = 140;
    const int left_x = x + 32, right_x = x + 418;
    round_rect(canvas, left_x, box_y, box_w, box_h, 12, COL_PANEL2);
    round_rect(canvas, right_x, box_y, box_w, box_h, 12, COL_PANEL2);
    char line[160];

    font_draw(&ui->font, canvas, left_x + 18, box_y + 10, "CURRENT", 10, COL_MUTED, 0, false);
    font_draw(&ui->font, canvas, left_x + 18, box_y + 28, "LANGUAGE", 9, COL_DIM, 0, false);
    font_draw(&ui->font, canvas, left_x + 18, box_y + 42,
              language_native(ui, state->current.language), 18, COL_TEXT, box_w - 36, true);
    snprintf(line, sizeof(line), "%s  ·  %s",
             language_full(state->current.language), state->current.language);
    font_draw(&ui->font, canvas, left_x + 18, box_y + 70, line, 10, COL_MUTED, box_w - 36, false);
    font_draw(&ui->font, canvas, left_x + 18, box_y + 94, "REGION", 9, COL_DIM, 0, false);
    region_text(ui, state->current.region, state->current.language, line, sizeof(line));
    font_draw(&ui->font, canvas, left_x + 18, box_y + 108, line, 11, COL_SOFT, box_w - 36, false);

    font_draw(&ui->font, canvas, right_x + 18, box_y + 10, "TARGET", 10, COL_CYAN, 0, false);
    font_draw(&ui->font, canvas, right_x + 18, box_y + 28, "LANGUAGE", 9, COL_DIM, 0, false);
    font_draw(&ui->font, canvas, right_x + 18, box_y + 42,
              language_native(ui, state->target.language), 18, COL_TEXT, box_w - 36, true);
    snprintf(line, sizeof(line), "%s  ·  %s",
             language_full(state->target.language), state->target.language);
    font_draw(&ui->font, canvas, right_x + 18, box_y + 70, line, 10, COL_MUTED, box_w - 36, false);
    font_draw(&ui->font, canvas, right_x + 18, box_y + 94, "REGION", 9, COL_DIM, 0, false);
    region_text(ui, state->target.region, state->target.language, line, sizeof(line));
    font_draw(&ui->font, canvas, right_x + 18, box_y + 108, line, 11, COL_SOFT, box_w - 36, false);

    arrow_right(canvas, x + 372, box_y + box_h / 2, COL_CYAN);

    font_draw(&ui->font, canvas, x + 32, y + 254,
              "HOME may keep the old text until it reloads. Games read the", 12, COL_MUTED, w - 64, false);
    font_draw(&ui->font, canvas, x + 32, y + 274,
              "new language on launch.", 12, COL_MUTED, w - 64, false);
    font_draw(&ui->font, canvas, x + 32, y + 294,
              "If the system UI lacks this exact pair, it uses its fallback.", 12, COL_MUTED, w - 64, false);
    font_draw(&ui->font, canvas, x + 32, y + 318,
              "X also turns Set Lang on KaiHEN boot ON for this target pair.",
              12, COL_CYAN, w - 64, false);

    int bx = x + 32;
    bx = footer_item(ui, canvas, bx, y + 354, "A", "Apply", COL_CYAN);
    bx = footer_item(ui, canvas, bx, y + 354, "X", "Apply + Boot ON", COL_CYAN);
    footer_item(ui, canvas, bx, y + 354, "B", "Cancel", COL_MUTED);
}

static void draw_auto_row(Ui *ui, Canvas *canvas, int x, int y, int w,
                          const char *title, const char *detail,
                          bool focused, bool selected) {
    if (selected)
        round_rect(canvas, x, y, w, 54, 10,
                   focused ? rgba(27, 58, 88, 255) : rgba(26, 40, 62, 255));
    if (selected)
        rect(canvas, x, y + 9, 3, 36, focused ? COL_CYAN : COL_MUTED);
    font_draw(&ui->font, canvas, x + 16, y + 7, title, 14,
              selected ? COL_TEXT : COL_SOFT, w - 32, true);
    font_draw(&ui->font, canvas, x + 16, y + 30, detail, 11,
              selected ? COL_MUTED : COL_DIM, w - 32, false);
}

static void draw_auto(Ui *ui, Canvas *canvas, const AppState *state) {
    dim(canvas);
    const int w = 880, h = 540;
    const int x = (1280 - w) / 2, y = (720 - h) / 2;
    const bool enabled = auto_lang_info_enabled(&state->auto_info);
    card(canvas, x, y, w, h, enabled ? COL_GREEN : COL_FOCUS);
    rect(canvas, x + 18, y + 1, w - 36, 2, enabled ? COL_GREEN : COL_CYAN);

    font_draw(&ui->font, canvas, x + 32, y + 22, "Set Lang on KaiHEN boot",
              23, COL_TEXT, 0, true);
    font_draw(&ui->font, canvas, x + 32, y + 56,
              "OFF unless enabled here. OFF means the plugin never auto-starts or writes settings.",
              12, COL_MUTED, 0, false);

    const int bx = x + 32, bw = w - 64;
    round_rect(canvas, bx, y + 84, bw, 108, 12, COL_PANEL2);
    const char *status_text = enabled ? "ON" : "OFF";
    if (!enabled && state->auto_info.installed && state->auto_info.manual_flag)
        status_text = "Disabled (flags/manual.flag)";
    font_draw(&ui->font, canvas, bx + 16, y + 96, "Status:", 13, COL_MUTED, 0, false);
    font_draw(&ui->font, canvas, bx + 80, y + 95, status_text, 14,
              enabled ? COL_GREEN : COL_SOFT, bw - 100, true);

    char line[256];
    if (state->auto_info.config_valid) {
        const Pair *saved = &state->auto_info.saved;
        char reg[96];
        region_text(ui, saved->region, saved->language, reg, sizeof(reg));
        snprintf(line, sizeof(line), "Saved: %s (%s) / %s",
                 language_native(ui, saved->language), saved->language, reg);
    } else {
        snprintf(line, sizeof(line), "Saved: none yet");
    }
    font_draw(&ui->font, canvas, bx + 16, y + 124, line, 13, COL_TEXT, bw - 32, false);
    snprintf(line, sizeof(line), "Plugin .nso: %s on SD (/kaihen/plugins/ns2-lang-auto/)",
             state->auto_info.installed ? "installed" : "not installed");
    font_draw(&ui->font, canvas, bx + 16, y + 154, line, 11, COL_MUTED, bw - 32, false);

    char reg_target[96];
    region_text(ui, state->target.region, state->target.language,
                reg_target, sizeof(reg_target));
    snprintf(line, sizeof(line), "Target to save:  %s (%s) · %s",
             language_native(ui, state->target.language),
             state->target.language, reg_target);
    font_draw(&ui->font, canvas, x + 32, y + 202, line, 13, COL_CYAN, w - 64, false);

    const int row_x = x + 32, row_w = w - 64;
    draw_auto_row(ui, canvas, row_x, y + 236, row_w,
                  "Enable / update Set Lang on KaiHEN boot",
                  "Installs plugin, saves target above (enabled=1), and starts it now.",
                  true, state->auto_focus == 0);
    draw_auto_row(ui, canvas, row_x, y + 298, row_w,
                  "Disable (keep plugin from auto-starting)",
                  "Writes flags/manual.flag + enabled=0 and stops a running instance.",
                  true, state->auto_focus == 1);

    if (state->auto_message[0]) {
        dot(canvas, x + 34, y + 374, 8, state->auto_ok ? COL_GREEN : COL_RED);
        font_draw(&ui->font, canvas, x + 50, y + 368, state->auto_message, 12,
                  state->auto_ok ? COL_GREEN : COL_RED, w - 82, false);
    } else if (state->auto_info.log_exists) {
        font_draw(&ui->font, canvas, x + 34, y + 368,
                  "Last plugin failure (sdmc:/switch/ns2-lang-tool/auto-lang.log):",
                  12, COL_YELLOW, w - 68, true);
        font_draw(&ui->font, canvas, x + 34, y + 392,
                  state->auto_info.log_preview, 11, COL_SOFT, w - 68, false);
    }
}

static int text_line_count(const char *text) {
    int lines = 1;
    for (const char *p = text; *p; ++p)
        if (*p == '\n') ++lines;
    return lines;
}

static void draw_result(Ui *ui, Canvas *canvas, const AppState *state) {
    dim(canvas);
    const int w = 820;
    const int line_h = font_line_height(&ui->font, 13);
    int h = 70 + text_line_count(state->result_detail) * line_h + 52 + 24;
    if (h < 250) h = 250;
    if (h > 560) h = 560;
    const int x = (1280 - w) / 2, y = (720 - h) / 2;
    card(canvas, x, y, w, h, state->result_ok ? COL_GREEN : COL_RED);
    rect(canvas, x + 18, y + 1, w - 36, 2, state->result_ok ? COL_GREEN : COL_RED);

    dot(canvas, x + 34, y + 28, 10, state->result_ok ? COL_GREEN : COL_RED);
    font_draw(&ui->font, canvas, x + 54, y + 20, state->result_title, 23,
              state->result_ok ? COL_GREEN : COL_RED, w - 90, true);
    font_draw(&ui->font, canvas, x + 34, y + 70, state->result_detail, 13,
              COL_TEXT, w - 68, false);

    int bx = x + 32;
    bx = footer_item(ui, canvas, bx, y + h - 52, "A", "Continue", COL_CYAN);
    footer_item(ui, canvas, bx, y + h - 52, "B", "Close", COL_MUTED);
}

static void draw_busy(Ui *ui, Canvas *canvas) {
    dim(canvas);
    const int w = 420, h = 120;
    const int x = (1280 - w) / 2, y = (720 - h) / 2;
    card(canvas, x, y, w, h, COL_FOCUS);
    font_draw(&ui->font, canvas, x + 28, y + 26, "Applying settings...", 20, COL_TEXT, 0, true);
    font_draw(&ui->font, canvas, x + 28, y + 62, "Please wait", 12, COL_MUTED, 0, false);
}

static void draw_error(Ui *ui, Canvas *canvas, const AppState *state) {
    const int w = 780, h = 280;
    const int x = (1280 - w) / 2, y = 220;
    card(canvas, x, y, w, h, COL_RED);
    rect(canvas, x + 18, y + 1, w - 36, 2, COL_RED);

    dot(canvas, x + 34, y + 28, 10, COL_RED);
    font_draw(&ui->font, canvas, x + 54, y + 20, state->status, 23, COL_RED, w - 90, true);
    font_draw(&ui->font, canvas, x + 34, y + 72, state->error, 13, COL_TEXT, w - 68, false);
    font_draw(&ui->font, canvas, x + 34, y + 160,
              "No settings were changed by this error.", 11, COL_MUTED, w - 68, false);

    int bx = x + 32;
    bx = footer_item(ui, canvas, bx, y + h - 52, "A", "Retry", COL_CYAN);
    footer_item(ui, canvas, bx, y + h - 52, "+", "Exit", COL_MUTED);
}

static int footer_item(Ui *ui, Canvas *canvas, int x, int y, const char *key,
                       const char *label, uint32_t accent) {
    round_rect(canvas, x, y, 24, 22, 7, rgba(32, 48, 70, 255));
    const int key_w = font_width(&ui->font, key, 12);
    font_draw(&ui->font, canvas, x + (24 - key_w) / 2,
              text_center_y(ui, y, 22, 12, key), key, 12, accent, 0, true);
    font_draw(&ui->font, canvas, x + 31,
              text_center_y(ui, y, 22, 12, label), label, 12, COL_MUTED, 0, false);
    return x + 31 + font_width(&ui->font, label, 12) + 18;
}

static void draw_footer(Ui *ui, Canvas *canvas, const AppState *state) {
    rect(canvas, 0, 660, 1280, 60, COL_FOOTER);
    rect(canvas, 0, 660, 1280, 1, COL_BORDER);

    int x = 40;
    const int y = 679;
    const char *status = state->status;
    uint32_t status_color = COL_DIM;

    switch (state->screen) {
    case SCREEN_CONFIRM:
        x = footer_item(ui, canvas, x, y, "A", "Apply", COL_CYAN);
        x = footer_item(ui, canvas, x, y, "X", "Apply + Boot ON", COL_CYAN);
        footer_item(ui, canvas, x, y, "B", "Cancel", COL_MUTED);
        status = "Confirm changes";
        status_color = COL_YELLOW;
        break;
    case SCREEN_RESULT:
        x = footer_item(ui, canvas, x, y, "A", "Continue", COL_CYAN);
        footer_item(ui, canvas, x, y, "B", "Close", COL_MUTED);
        status_color = state->result_ok ? COL_GREEN : COL_RED;
        break;
    case SCREEN_BUSY:
        status = "Applying";
        status_color = COL_CYAN;
        break;
    case SCREEN_ERROR:
        x = footer_item(ui, canvas, x, y, "A", "Retry", COL_CYAN);
        footer_item(ui, canvas, x, y, "+", "Exit", COL_MUTED);
        status_color = COL_RED;
        break;
    case SCREEN_AUTO:
        x = footer_item(ui, canvas, x, y, "A", "Run selected", COL_CYAN);
        footer_item(ui, canvas, x, y, "B", "Back", COL_MUTED);
        status = auto_lang_info_enabled(&state->auto_info)
                     ? "Boot auto: ON" : "Boot auto: OFF";
        status_color = auto_lang_info_enabled(&state->auto_info)
                           ? COL_GREEN : COL_MUTED;
        break;
    case SCREEN_MAIN:
    default:
        x = footer_item(ui, canvas, x, y, "A", "Apply", COL_CYAN);
        x = footer_item(ui, canvas, x, y, "B", "Reset", COL_MUTED);
        x = footer_item(ui, canvas, x, y, "Y", "Refresh", COL_MUTED);
        x = footer_item(ui, canvas, x, y, "X", "Auto", COL_CYAN);
        x = footer_item(ui, canvas, x, y, "+", "Exit", COL_MUTED);
        font_draw(&ui->font, canvas, x + 6, y + 4,
                  "D-pad/Stick Move   L/R Switch", 11, COL_DIM, 0, false);
        if (strcmp(status, "Ready") == 0) status_color = COL_GREEN;
        else if (strcmp(status, "Applied") == 0) status_color = COL_GREEN;
        else if (strcmp(status, "Failed") == 0) status_color = COL_RED;
        else if (strcmp(status, "Target changed") == 0) status_color = COL_CYAN;
        else status_color = COL_MUTED;
        break;
    }

    if (status && status[0]) {
        const int sw = font_width(&ui->font, status, 11);
        const int sx = 1280 - 40 - sw;
        dot(canvas, sx - 14, 687, 6, status_color);
        font_draw(&ui->font, canvas, sx,
                  text_center_y(ui, 660, 60, 11, status), status, 11, COL_MUTED, 0, false);
    }
}

bool ui_open(Ui *ui, char *error, size_t error_size) {
    debug_log("  ui font begin");
    if (!font_open(&ui->font, error, error_size)) {
        debug_log("  ui font failed");
        return false;
    }
    debug_log("  ui font ok");
    ui->logo.width = kLogoWidth;
    ui->logo.height = kLogoHeight;
    ui->logo.pixels = kLogoRgba;
    debug_log("  ui open done");
    return true;
}

void ui_close(Ui *ui) {
    ui->logo.pixels = NULL;
    font_close(&ui->font);
}

void ui_render(Ui *ui, Canvas *canvas, const AppState *state) {
    const float scale_x = (float)canvas->width / 1280.0f;
    const float scale_y = (float)canvas->height / 720.0f;
    g_scale = scale_x < scale_y ? scale_x : scale_y;
    if (g_scale <= 0.0f) g_scale = 1.0f;
    g_off_x = (canvas->width - (int)lroundf(1280.0f * g_scale)) / 2;
    g_off_y = (canvas->height - (int)lroundf(720.0f * g_scale)) / 2;
    font_set_transform(g_scale, g_off_x, g_off_y);

    fill_gradient(canvas, COL_BG_TOP, COL_BG_BOTTOM);
    draw_header(ui, canvas, state);

    switch (state->screen) {
    case SCREEN_CONFIRM:
        draw_main(ui, canvas, state);
        draw_confirm(ui, canvas, state);
        break;
    case SCREEN_RESULT:
        draw_main(ui, canvas, state);
        draw_result(ui, canvas, state);
        break;
    case SCREEN_BUSY:
        draw_main(ui, canvas, state);
        draw_busy(ui, canvas);
        break;
    case SCREEN_ERROR:
        draw_error(ui, canvas, state);
        break;
    case SCREEN_AUTO:
        draw_main(ui, canvas, state);
        draw_auto(ui, canvas, state);
        break;
    case SCREEN_MAIN:
    default:
        draw_main(ui, canvas, state);
        break;
    }

    draw_footer(ui, canvas, state);
}
