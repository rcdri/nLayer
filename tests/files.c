/* For tests/emu.py: files and memory in the program's task and in TI-OS's GUI task, at the same time. A bar at the bottom: green, all is
 * right so far, and longer with every round; red, not. */
#include "layer_draw.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

static volatile unsigned rounds, gui_rounds, wrong;
static void round_trip(const char *path, unsigned n)
{
    enum { SIZE = 6000 };
    unsigned char *a = malloc(SIZE), *b = malloc(SIZE + 100);
    if (!a || !b) { ++wrong; free(a); free(b); return; }
    for (unsigned i = 0; i < SIZE; ++i) a[i] = (unsigned char)(i * 7 + n);
    FILE *f = fopen(path, "wb");
    if (!f || fwrite(a, 1, SIZE, f) != SIZE || fprintf(f, "%u", n) < 1) ++wrong;
    if (f && fclose(f)) ++wrong;
    f = fopen(path, "rb");
    unsigned got = ~n;
    if (!f || fread(b, 1, SIZE, f) != SIZE || fscanf(f, "%u", &got) != 1 || got != n || memcmp(a, b, SIZE)) ++wrong;
    if (f) fclose(f);
    if (remove(path)) ++wrong;
    free(a);
    free(b);
}
/* open()'s flags: what is in a file is lost only when that was asked for */
static long size_of(const char *path) { struct stat st; return stat(path, &st) ? -1 : (long)st.st_size; }
static void flags(const char *path)
{
    static const struct { int how; long before, after; bool opens; } t[] = {
        {O_WRONLY | O_CREAT | O_TRUNC, -1, 0, true}, {O_WRONLY | O_CREAT | O_TRUNC, 9, 0, true}, {O_WRONLY | O_CREAT | O_EXCL, 9, 9, false},
        {O_WRONLY | O_CREAT | O_EXCL, -1, 0, true}, {O_WRONLY, 9, 9, true}, {O_WRONLY, -1, -1, false}, {O_WRONLY | O_CREAT, 9, 9, true},
        {O_RDWR, 9, 9, true}, {O_RDWR | O_CREAT, -1, 0, true}, {O_RDWR | O_CREAT, 9, 9, true}, {O_RDWR | O_TRUNC, 9, 0, true},
        {O_WRONLY | O_CREAT | O_APPEND, 9, 9, true}, {O_WRONLY | O_CREAT | O_APPEND, -1, 0, true}, {O_WRONLY | O_APPEND, -1, -1, false},
        {O_RDONLY, 9, 9, true}, {O_RDONLY, -1, -1, false}};
    for (unsigned i = 0; i < sizeof t / sizeof *t; ++i) {
        remove(path);
        if (t[i].before >= 0) { FILE *f = fopen(path, "wb"); if (f) { fwrite("123456789", 1, (size_t)t[i].before, f); fclose(f); } }
        int fd = open(path, t[i].how, 0666);
        if ((fd >= 0) != t[i].opens) ++wrong;
        if (fd >= 0) close(fd);
        if (size_of(path) != t[i].after) ++wrong;
    }
    remove(path);
}
static LayerPatch bar = {.x = 0, .y = 232, .w = 200, .h = 8};
static void draw(void)
{
    layer_rect(0, 232, 200, 8, LAYER_RGB(0, 0, 0), 256);
    layer_rect(0, 232, (int)(rounds < 10 ? rounds : 10) * 10, 8, wrong ? LAYER_RGB(255, 0, 0) : LAYER_RGB(0, 220, 0), 256);
    layer_rect(100, 232, (int)(gui_rounds < 10 ? gui_rounds : 10) * 10, 8, wrong ? LAYER_RGB(255, 0, 0) : LAYER_RGB(0, 220, 0), 256);
}
static void in_gui(void *unused) { (void)unused; round_trip("/documents/lay_gui.tns", gui_rounds); ++gui_rounds; }
static void tick(void)
{
    if (!rounds) flags("/documents/lay_flag.tns");
    round_trip("/documents/lay_task.tns", rounds);
    ++rounds;
    layer_call(in_gui, 0);
    layer_patch(&bar, draw);
}
int main(void)
{
    static const LayerApp app = {.id = LAYER_ID('f', 'i', 'l', 'e'), .name = "Files", .version = "1", .tick = tick, .tick_ms = 10, .stack = 12000};
    return layer_main(&app);
}
