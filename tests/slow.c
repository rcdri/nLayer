/* For tests/emu.py: a tick that takes twenty seconds and does not look at layer_quitting(). Ctrl+Doc unloads it. */
#include "layer_draw.h"
static void tick(void) { for (uint32_t t0 = layer_ms(); layer_ms() - t0 < 20000;) layer_sleep(20); }
static void start(void) { layer_hotkey(LAYER_KEY_CTRL_DOC, LAYER_CTRL, layer_quit); }
int main(void)
{
    static const LayerApp app = {.id = LAYER_ID('s', 'l', 'o', 'w'), .name = "Slow", .version = "1", .start = start, .tick = tick, .tick_ms = 10};
    return layer_main(&app);
}
