/* A clock with the date that belongs to the home screen: it is not there in documents, in the Scratchpad or in the file browser, and TI-OS's
 * menus and dialogs lie on top of it. */
#include "layer_draw.h"
#include <stdio.h>
#include <time.h>

static LayerPatch card = {.x = 10, .y = 98, .w = 144, .h = 56, .where = LAYER_HOME, .behind = true};

static void draw(void)
{
    static const char *const days[] = {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"};
    static const char *const months[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    time_t now = *(volatile uint32_t *)0x90090000;               /* the calculator's clock */
    struct tm t;
    char text[32];
    gmtime_r(&now, &t);
    layer_round(card.x, card.y, card.w, card.h, 10, LAYER_RGB(40, 90, 200), 150);
    snprintf(text, sizeof text, "%02d:%02d:%02d", t.tm_hour, t.tm_min, t.tm_sec);
    layer_text(&layer_large, card.x + 12, card.y + 8, text, LAYER_RGB(255, 255, 255), 0);
    snprintf(text, sizeof text, "%s, %d %s", days[t.tm_wday], t.tm_mday, months[t.tm_mon]);
    layer_text(&layer_small, card.x + 12, card.y + 36, text, LAYER_RGB(200, 215, 245), 0);
}
static void tick(void) { layer_patch(&card, draw); }

int main(void)
{
    static const LayerApp app = {.id = LAYER_ID('h', 'o', 'm', 'e'), .name = "Home clock", .version = "1", .tick = tick, .tick_ms = 200};
    return layer_main(&app);
}
