/* A card that belongs to the home screen: the time and the date, or a stopwatch with buttons to click. It is not there in documents, in the
 * Scratchpad or in the file browser, and TI-OS's menus and dialogs lie on top of it. */
#include "layer_draw.h"
#include <stdio.h>
#include <time.h>

#define WHITE LAYER_RGB(255, 255, 255)
#define PALE  LAYER_RGB(200, 215, 245)
#define X 10
#define Y 98
static bool click(const LayerInput *in);
static LayerPatch card = {.x = X, .y = Y, .w = 144, .h = 56, .where = LAYER_HOME, .behind = true, .click = click};

static bool stopwatch, counting;
static uint32_t since, before;                                   /* ms */
static uint32_t counted(void) { return before + (counting ? layer_ms() - since : 0); }

typedef struct { int x, y, w, h; } Box;
static const Box go = {X + 8, Y + 33, 60, 18}, reset = {X + 76, Y + 33, 60, 18};
static bool in_box(const Box *b, int x, int y) { return x >= b->x && x < b->x + b->w && y >= b->y && y < b->y + b->h; }
static void button(const Box *b, const char *text)
{
    bool over = layer_over(&card, b->x, b->y, b->w, b->h);       /* the pointer is on it */
    layer_round(b->x, b->y, b->w, b->h, 6, over ? WHITE : LAYER_RGB(90, 140, 240), over ? 256 : 160);
    layer_text(&layer_small, b->x + (b->w - layer_text_width(&layer_small, text)) / 2, b->y + 2, text, over ? LAYER_RGB(20, 50, 130) : WHITE, 0);
}

static void draw(void)
{
    static const char *const days[] = {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"};
    static const char *const months[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    char text[32];
    layer_round(X, Y, card.w, card.h, 10, LAYER_RGB(40, 90, 200), 150);
    if (stopwatch) {
        uint32_t ms = counted();
        snprintf(text, sizeof text, "%lu:%02lu.%lu", (unsigned long)(ms / 60000), (unsigned long)(ms / 1000 % 60), (unsigned long)(ms / 100 % 10));
        layer_text(&layer_large, X + 12, Y + 7, text, WHITE, 0);
        button(&go, counting ? "Stop" : "Start");
        button(&reset, "Reset");
        return;
    }
    time_t now = *(volatile uint32_t *)0x90090000;               /* the calculator's clock */
    struct tm t;
    gmtime_r(&now, &t);
    snprintf(text, sizeof text, "%02d:%02d:%02d", t.tm_hour, t.tm_min, t.tm_sec);
    layer_text(&layer_large, X + 12, Y + 8, text, WHITE, 0);
    snprintf(text, sizeof text, "%s, %d %s", days[t.tm_wday], t.tm_mday, months[t.tm_mon]);
    layer_text(&layer_small, X + 12, Y + 36, text, PALE, 0);
}
static bool click(const LayerInput *in)
{
    if (stopwatch && in_box(&go, in->x, in->y)) {
        if (counting) before = counted();
        since = layer_ms();
        counting = !counting;
    } else if (stopwatch && in_box(&reset, in->x, in->y)) {
        before = 0;
        since = layer_ms();
    } else stopwatch = !stopwatch;                               /* anywhere else on the card: the other side of it */
    return true;
}
static void tick(void) { layer_patch(&card, draw); }

int main(void)
{
    static const LayerApp app = {.id = LAYER_ID('h', 'o', 'm', 'e'), .name = "Home clock", .version = "2", .tick = tick, .tick_ms = 100};
    return layer_main(&app);
}
