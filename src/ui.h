#pragma once
#include "app.h"
#include "font.h"

#include <stddef.h>
#include <stdint.h>

typedef struct Canvas {
    uint32_t *pixels;
    int width;
    int height;
    int stride;
} Canvas;

static inline uint32_t rgba(int r, int g, int b, int a) {
    return ((uint32_t)a << 24) | ((uint32_t)b << 16) | ((uint32_t)g << 8) | (uint32_t)r;
}

typedef struct {
    int width;
    int height;
    const uint32_t *pixels;
} Image;

typedef struct {
    Font font;
    Image logo;
} Ui;

bool ui_open(Ui *ui, char *error, size_t error_size);
void ui_close(Ui *ui);
void ui_render(Ui *ui, Canvas *canvas, const AppState *state);
