/* A clock that is always there, over whatever TI-OS shows. Rest the pointer in the top left corner, or press Ctrl+Menu, for a panel with a
 * stopwatch: Enter starts and stops it, Tab sets it to 0, Del unloads the program. The stopwatch runs on while the panel is closed. */
#include "layer_draw.h"
#include <stdio.h>

#define WHITE LAYER_RGB(255, 255, 255)
#define GREY  LAYER_RGB(170, 176, 190)
#define BLUE  LAYER_RGB(70, 150, 255)

static LayerPatch line = {.x = 132, .y = 0, .w = 56, .h = 16}, ring = {.x = 2, .y = 2, .w = 20, .h = 20};
static volatile bool counting;
static uint32_t since, before;                      /* ms */
static int near;                                    /* how long the pointer has rested in the corner: 0..256 */

static uint32_t counted(void) { return before + (counting ? layer_ms() - since : 0); }

static void draw_time(void)
{
    char t[16];
    uint32_t s = *(volatile uint32_t *)0x90090000 % 86400;       /* the calculator's clock */
    snprintf(t, sizeof t, "%lu:%02lu:%02lu", (unsigned long)(s / 3600), (unsigned long)(s / 60 % 60), (unsigned long)(s % 60));
    layer_round(line.x, -6, line.w, 22, 6, counting ? BLUE : LAYER_RGB(24, 26, 32), 230);
    layer_text(&layer_small, line.x + (line.w - layer_text_width(&layer_small, t)) / 2, 1, t, WHITE, 0);
}
static void draw_ring(void) { layer_round(ring.x, ring.y, ring.w * near / 256, ring.w * near / 256, 10, BLUE, 200); }

static void panel(void)
{
    if (!layer_open()) return;
    for (;;) {
        char t[24];
        uint32_t ms = counted();
        snprintf(t, sizeof t, "%lu:%02lu.%lu", (unsigned long)(ms / 60000), (unsigned long)(ms / 1000 % 60), (unsigned long)(ms / 100 % 10));
        layer_panel(80, 60, 160, 104, 12, LAYER_RGB(24, 26, 32), 244, 90);
        layer_text(&layer_small, 96, 72, "Stopwatch", GREY, 0);
        layer_text(&layer_large, 96, 90, t, counting ? BLUE : WHITE, 0);
        layer_text(&layer_small, 96, 124, counting ? "Enter  stop" : "Enter  start", GREY, 0);
        layer_text(&layer_small, 96, 140, "Tab  reset     Del  unload", GREY, 0);
        layer_show();
        LayerInput in = layer_input(100);
        if (in.what == LAYER_NOTHING) continue;
        if (in.what == LAYER_KEY && (in.key == LAYER_KEY_ENTER || in.ch == '\n')) {
            if (counting) before = counted();
            since = layer_ms();
            counting = !counting;
        } else if (in.what == LAYER_KEY && in.key == LAYER_KEY_TAB) {
            before = 0;
            since = layer_ms();
        } else {
            if (in.what == LAYER_CLICK && in.x >= 80 && in.x < 240 && in.y >= 60 && in.y < 164) continue;
            layer_close();
            if (in.what == LAYER_KEY && in.key == LAYER_KEY_DEL) layer_quit();
            return;
        }
    }
}
static void panel_call(void *unused) { (void)unused; panel(); }

static void tick(void)
{
    static uint32_t drawn;
    if (layer_corner(1000, &near)) layer_call(panel_call, 0);
    if (near) layer_patch(&ring, draw_ring);
    else layer_patch_off(&ring);
    if (layer_ms() - drawn >= 100) { drawn = layer_ms(); layer_patch(&line, draw_time); }
}
static void start(void) { layer_hotkey(LAYER_KEY_CTRL_MENU, LAYER_CTRL, panel); }

int main(void)
{
    static const LayerApp app = {.id = LAYER_ID('c', 'l', 'c', 'k'), .name = "Clock", .version = "1", .start = start, .tick = tick, .tick_ms = 20};
    return layer_main(&app);
}
