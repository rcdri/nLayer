/* The smallest popup: Ctrl+Doc, anywhere in TI-OS. Any key closes it, Del unloads the program. */
#include "layer_draw.h"

static void popup(void)
{
    if (!layer_open()) return;
    layer_panel(60, 80, 200, 72, 10, LAYER_RGB(24, 26, 32), 240, 90);
    layer_text(&layer_medium, 76, 92, "Hello from nLayer", LAYER_RGB(255, 255, 255), 0);
    layer_text(&layer_small, 76, 116, "Any key closes it, Del unloads", LAYER_RGB(170, 176, 190), 176);
    layer_show();
    LayerInput in;
    do in = layer_input(10000); while (in.what == LAYER_NOTHING);
    layer_close();
    if (in.what == LAYER_KEY && in.key == LAYER_KEY_DEL) layer_quit();
}

static void start(void) { layer_hotkey(LAYER_KEY_CTRL_DOC, LAYER_CTRL, popup); }

int main(void)
{
    static const LayerApp app = {.id = LAYER_ID('h', 'e', 'l', 'o'), .name = "Hello", .version = "1", .start = start, .open = popup};
    return layer_main(&app);
}
