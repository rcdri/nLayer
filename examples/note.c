/* A sticky note on the home screen: click on it and type. Esc, or a click somewhere else, and TI-OS has the keys again. The text is kept in
 * My Documents/ndless/note.txt.tns. */
#include "layer_draw.h"
#include <stdio.h>
#include <string.h>

#define FILE_NAME "/documents/ndless/note.txt.tns"
#define X 10
#define Y 208
static bool click(const LayerInput *in), key(const LayerInput *in);
static LayerPatch note = {.x = X, .y = Y, .w = 300, .h = 26, .where = LAYER_HOME, .behind = true, .click = click, .key = key};
static char text[40];
static volatile bool changed;

static void draw(void)
{
    bool typing = layer_focused(&note), over = layer_over(&note, X, Y, note.w, note.h);
    layer_round(X, Y, note.w, note.h, 7, LAYER_RGB(255, 222, 110), typing ? 256 : over ? 235 : 205);
    int x = X + 10 + layer_text(&layer_medium, X + 10, Y + 5, text[0] || typing ? text : "Click to write a note", LAYER_RGB(60, 45, 0), 0);
    if (typing && layer_ms() / 500 % 2) layer_rect(x + 1, Y + 5, 2, 16, LAYER_RGB(60, 45, 0), 256);
}
static bool click(const LayerInput *in) { (void)in; return true; }          /* that gives it the keys */
static bool key(const LayerInput *in)
{
    size_t n = strlen(text);
    if (in->key == LAYER_KEY_DEL) { if (n) text[n - 1] = 0; }
    else if (in->key == LAYER_KEY_ENTER || in->ch == '\n' || in->ch == '\r') layer_focus(NULL);
    else if (in->ch >= 32 && in->ch < 127) { if (n + 1 < sizeof text && layer_text_width(&layer_medium, text) < note.w - 34) { text[n] = (char)in->ch; text[n + 1] = 0; } }
    else return in->key != LAYER_KEY_ESC;                                   /* TI-OS gets no arrow keys meanwhile */
    changed = true;
    return true;
}
static void tick(void)
{
    if (changed && !layer_focused(&note)) {
        changed = false;
        FILE *f = fopen(FILE_NAME, "wb");
        if (f) { fputs(text, f); fclose(f); }
    }
    layer_patch(&note, draw);
}
static void start(void)
{
    FILE *f = fopen(FILE_NAME, "rb");
    if (!f) return;
    text[fread(text, 1, sizeof text - 1, f)] = 0;
    fclose(f);
}

int main(void)
{
    static const LayerApp app = {.id = LAYER_ID('n', 'o', 't', 'e'), .name = "Note", .version = "1", .start = start, .tick = tick, .tick_ms = 100};
    return layer_main(&app);
}
