/* nLayer. Copyright (C) 2026 rcdri. Mozilla Public License 2.0, see include/layer.h. */
/* Pictures over TI-OS: whole screens, and patches.
 *
 * TI-OS draws into a picture in memory. Ten times a second, or when it is asked to, a DMA copies that to the display. The DMA sees the
 * memory, not the processor's data cache, and TI-OS cleans nothing for it: it only ever writes there, and a write alone does not bring
 * a line into the cache. Reading does. So whatever is read here is written back and thrown out again (os_flush) right away; else a line
 * stays behind in the cache, and what anybody writes to it does not reach the display for a while. */
#include "own.h"
#include <string.h>

static uint16_t canvas[LAYER_W * LAYER_H] __attribute__((aligned(32))), under[LAYER_W * LAYER_H] __attribute__((aligned(32)));
uint16_t *layer_target = canvas;
static volatile bool open_;
void layer_noclip(void);
void layer_clip(int, int, int, int);

volatile uint16_t *os_picture(void)
{
    uint32_t p = R32(osd->display + 4);
    return p >= 0x10000000u && p < 0x14000000u && !(p & 1u) ? (volatile uint16_t *)(uintptr_t)p : NULL;
}
static void refresh(void)
{
    uint32_t was = layer_lock();
    os->refresh((void *)(uintptr_t)osd->display);
    layer_unlock(was);
}

/* ---------------------------------------------------------------------------------------- patches */
static uint16_t stage[LAYER_W * 40];         /* a patch is made here first: the DMA never finds a half finished one */
#define ROW(img, p, y_) ((img) + ((p)->y + (y_)) * LAYER_W + (p)->x)

bool layer_patch(LayerPatch *p, void (*draw)(void))
{
    volatile uint16_t *os_pic = os_picture();
    if (!os_pic || hub->screens || p->x < 0 || p->y < 0 || p->w <= 0 || p->h <= 0 || p->h > 40 || p->x + p->w > LAYER_W || p->y + p->h > LAYER_H) return false;
    if (!p->under) {
        extern void *malloc(size_t);
        uint16_t *m = malloc((size_t)p->w * (size_t)p->h * 4u);
        if (!m) return false;
        p->mine = m + p->w * p->h;
        p->on = false;
        p->under = m;
        uint32_t was = layer_lock();
        p->next = hub->patches;
        hub->patches = p;
        layer_unlock(was);
    }
    uint16_t *pic = (uint16_t *)(uintptr_t)os_pic;
    for (int y = 0, i = 0; y < p->h; ++y) {
        const uint16_t *r = ROW(pic, p, y);
        uint16_t *s = stage + y * LAYER_W + p->x;
        for (int x = 0; x < p->w; ++x, ++i) {
            uint16_t c = r[x];
            if (!p->on || c != p->mine[i]) p->under[i] = c;          /* TI-OS has painted here since */
            s[x] = p->under[i];
        }
        os_flush(r, (size_t)p->w * 2);
    }
    uint16_t *before = layer_target;
    layer_target = (uint16_t *)((uintptr_t)stage - (uintptr_t)(p->y * LAYER_W) * sizeof *stage);
    layer_clip(p->x, p->y, p->w, p->h);
    draw();
    layer_target = before;
    layer_noclip();
    uint32_t was = layer_lock();                                     /* between a screen that opens and this */
    bool go = !hub->screens;
    if (go) {
        for (int y = 0, i = 0; y < p->h; ++y) {
            uint16_t *r = ROW(pic, p, y);
            const uint16_t *s = stage + y * LAYER_W + p->x;
            for (int x = 0; x < p->w; ++x, ++i) { p->mine[i] = s[x]; r[x] = s[x]; }
            os_flush(r, (size_t)p->w * 2);
        }
        p->on = true;
    }
    layer_unlock(was);
    return go;
}

static void lift(const LayerPatch *p, uint16_t *img)
{
    if (!p->on) return;
    for (int y = 0, i = 0; y < p->h; ++y) {
        uint16_t *r = ROW(img, p, y);
        for (int x = 0; x < p->w; ++x, ++i) if (r[x] == p->mine[i]) r[x] = p->under[i];
        os_flush(r, (size_t)p->w * 2);
    }
}
void patches_lift(uint16_t *picture)
{
    for (LayerPatch *p = hub->patches; p; p = p->next) { lift(p, picture); p->on = false; }
}
void layer_patch_off(LayerPatch *p)
{
    extern void free(void *);
    if (!p->under) return;
    uint32_t was = layer_lock();
    volatile uint16_t *pic = os_picture();
    if (pic && !hub->screens) lift(p, (uint16_t *)(uintptr_t)pic);
    for (LayerPatch *volatile *at = &hub->patches; *at; at = (LayerPatch *volatile *)&(*at)->next)
        if (*at == p) { *at = p->next; break; }
    layer_unlock(was);
    p->on = false;
    free(p->under);
    p->under = p->mine = NULL;
}
void patches_drop(void)
{
    uintptr_t from, to;
    for (LayerPatch *p = hub->patches, *next; p; p = next) {
        next = p->next;
        if (os_heap_block((uintptr_t)&own, &from, &to) && (uintptr_t)p >= from && (uintptr_t)p < to) layer_patch_off(p);
    }
}

/* ------------------------------------------------------------------------- what comes in meanwhile */
#define NIN 32u
static LayerInput in[NIN];
static unsigned in_wr, in_rd;
#define NKEPT 48
static struct s_ns_event kept[NKEPT];        /* neither a key nor the pad: TI-OS gets those back */
static int nkept;
static bool leave;
static uint32_t opened, last_move, last_shown;
static int px, py;

static void put(LayerWhat what, const struct s_ns_event *e, int x, int y)
{
    if (in_wr - in_rd >= NIN) return;
    LayerInput *i = &in[in_wr++ % NIN];
    memset(i, 0, sizeof *i);
    i->what = what;
    i->key = (uint8_t)e->key;
    i->ch = e->ascii;
    i->shift = (e->modifiers & 3u) != 0;
    i->ctrl = (e->modifiers & 4u) != 0;
    i->x = x < 0 ? 0 : x >= LAYER_W ? LAYER_W - 1 : x;
    i->y = y < 0 ? 0 : y >= LAYER_H ? LAYER_H - 1 : y;
}
static void keep(const struct s_ns_event *e)
{
    if (nkept == NKEPT) memmove(kept, kept + 1, sizeof *kept * (size_t)--nkept);
    kept[nkept++] = *e;
}

/* "Get ready to sleep" */
bool event_for_sleep(const struct s_ns_event *e) { return (e->type & 0xFFu) == 0x20 && (e->unknown & 0xFFFFu) == 0x1B98u && (e->unknown >> 16 & 0x80u); }
/* A computer has asked for a file by TI's own link, and waits until TI-OS has saved the document */
bool event_for_link(const struct s_ns_event *e)
{
    uintptr_t m = e->cursor_y;
    return (e->type & 0xFFu) == 0x20 && (e->unknown & 0xFFFFu) == 0x1B9Au && !(m & 3u) && m >= 0x10000000u && m < 0x13FFF000u &&
           *(const uint8_t *)m == 1 && *(const uint32_t *)(m + 0x410u);
}

static void watch_pointer(void)
{
    int x = px, y = py;
    uint32_t now = layer_ms();
    if (!layer_pointer(&x, &y)) return;
    if (x != px || y != py) last_move = now;
    px = x;
    py = y;
    last_shown = now;
}

void screen_event(struct s_ns_event *e)
{
    unsigned key = e->key & 0xFFFFu, type = e->type & 0xFFu;
    if ((type == 8 || type == 0x10) && (key == 0xAA || key == 0xAB)) {                  /* Ctrl and Shift: TI-OS shows them at the top */
        keep(e);
        e->type = 0;
        return;
    }
    switch (type) {
    case 0: return;
    case 2: put(LAYER_CLICK, e, (int)e->cursor_x, (int)e->cursor_y); break;
    case 8:
        if (key == 0xF0) { keep(e); leave = true; break; }                              /* Ctrl+On */
        if (key == LAYER_KEY_HOME && layer_ms() - opened < 800) break;                  /* it may just have woken TI-OS */
        if (key == 0x01 || key == 0xFB) { put(LAYER_CLICK, e, px, py); break; }         /* the middle of the pad, no pointer showing */
        /* An edge of the pad is an arrow key to TI-OS. But when the finger has just moved the pointer somewhere it means a click there */
        if ((key & 0xCFu) == 0x07 && layer_ms() - last_shown < 1000 && layer_ms() - last_move < 700) { put(LAYER_CLICK, e, px, py); break; }
        put(LAYER_KEY, e, px, py);
        break;
    case 0x20: {
        unsigned cmd = e->unknown & 0xFFFFu;
        if (cmd == 0x1B71u || cmd == 0x1B72u) return;                                   /* TI-OS's second, and the cursor's blinking */
        if (event_for_sleep(e) || event_for_link(e)) leave = true;
        keep(e);
        break;
    }
    default: break;                                                                     /* moved, let go */
    }
    e->type = 0;
}

/* TI-OS's own get_event, as TI-OS would call it: so every hook in there does its work as always, whoever it belongs to, and TI-OS does not
 * think that it is busy and show its clock. It would wait for ever for an event, so only when one is there; now and then one is sent. */
static void pump(void)
{
    static uint32_t last;
    uint32_t now = layer_ms();
    if (now - last >= 300) own_wake();
    for (int n = 0; n < 40 && R32(osd->queue + 0x28) < R32(osd->queue + 0x1c); ++n) {
        struct s_ns_event e;
        memset(&e, 0, sizeof e);
        os->get_event(&e);
        last = now;
    }
    watch_pointer();
}

/* ------------------------------------------------------------------------------------- the screen */
bool layer_is_open(void) { return open_; }
uint16_t *layer_canvas(void) { return canvas; }
const uint16_t *layer_under(void) { return under; }

/* TI-OS's plain arrow, instead of the clock, the hand or the text cursor that may be there. The controller's sprite: 32 x 32, two bits a
 * pixel (0 black, 1 white, 2 clear), turned like the display */
#define CURSOR 0xC0000C00u
static const char *const arrow_shape[16] = {
    ".o", "o#o", "o##o", "o###o", "o####o", "o#####o", "o######o", "o#######o", "o########o", "o#####ooo", "o##o###o", "o#oo###o", ".o..o###o",
    "....o###o", ".....o##o", "......oo"};
static void arrow(bool on)
{
    static uint32_t mine[64], before[64];
    static bool up;
    if (R32(CURSOR + 4) & 1u) return;                                                   /* 64 x 64: not TI-OS's */
    if (!mine[0]) {
        uint8_t *b = (uint8_t *)mine;
        memset(b, 0xAA, sizeof mine);
        for (int v = 0; v < 16; ++v)
            for (int u = 0; arrow_shape[v][u]; ++u) {
                if (arrow_shape[v][u] == '.') continue;
                int i = u * 32 + 31 - v, sh = (3 - (i & 3)) * 2;
                b[i >> 2] = (uint8_t)((b[i >> 2] & ~(3 << sh)) | (arrow_shape[v][u] == 'o' ? 1 << sh : 0));
            }
    }
    uint32_t was = layer_lock(), ctl = R32(CURSOR), at = 0xC0000800u + ((ctl >> 4 & 3u) << 8);
    bool ours = true;
    for (unsigned i = 0; i < 64 && ours; ++i) ours = R32(at + 4 * i) == mine[i];
    const uint32_t *load = on && !ours ? mine : !on && ours && up ? before : NULL;
    if (load) {
        if (on) for (unsigned i = 0; i < 64; ++i) before[i] = R32(at + 4 * i);
        R32(CURSOR) = ctl & ~1u;
        for (unsigned i = 0; i < 64; ++i) R32(at + 4 * i) = load[i];
        R32(CURSOR) = ctl;
    }
    up = on && (up || !ours);
    layer_unlock(was);
    /* after its clock TI-OS leaves the arrow there although its pointer is asleep: it looks usable, but is not */
    if (on && !R32(osd->awake) && R32(osd->shape) != 7)
        for (int n = *(volatile const int16_t *)(uintptr_t)osd->shown; n >= 0 && n < 8; --n) os->hide_pointer();
}

bool layer_open(void)
{
    volatile uint16_t *pic = os_picture();
    if (open_ || hub->screens || !pic || os->current_task() != hub->gui) return false;
    in_wr = in_rd = 0;
    nkept = 0;
    leave = false;
    opened = layer_ms();
    last_move = last_shown = opened - 5000;
    open_ = true;
    uint32_t was = layer_lock();
    ++hub->screens;                                             /* no patch is drawn from here on */
    layer_unlock(was);
    pump();                                                     /* what TI-OS still paints before its next event belongs in the picture */
    in_wr = in_rd = 0;                                          /* and what was pressed until now is not for the screen */
    memcpy(under, (const uint16_t *)(uintptr_t)pic, sizeof under);
    os_flush((const uint16_t *)(uintptr_t)pic, sizeof under);
    patches_lift(under);
    memcpy(canvas, under, sizeof canvas);
    layer_target = canvas;
    layer_noclip();
    arrow(true);
    return true;
}

static void show(const uint16_t *what)
{
    volatile uint16_t *pic = os_picture();
    if (!pic) return;
    memcpy((uint16_t *)(uintptr_t)pic, what, sizeof canvas);
    os_flush((const uint16_t *)(uintptr_t)pic, sizeof canvas);
    refresh();
}
void layer_show(void) { if (open_) show(canvas); }

LayerInput layer_input(unsigned wait_ms)
{
    static const LayerInput nothing, go = {.what = LAYER_LEAVE};
    static uint32_t looked;
    if (!open_) return go;
    for (uint32_t t0 = layer_ms();;) {
        pump();
        if (in_rd != in_wr) return in[in_rd++ % NIN];
        if (leave || layer_quitting()) return go;
        uint32_t now = layer_ms();
        if (now - looked > 300) { looked = now; arrow(true); }
        if (now - t0 >= wait_ms) return nothing;
        os->rest(1);
    }
}

/* the keypad's matrix, the On key and the pad's button */
static bool anything_down(void)
{
    for (uint32_t a = 0x900E0010u; a < 0x900E0020u; a += 4) if (R32(a)) return true;
    return !(R32(0x90140810u) & 0x100u) || (layer_finger() && R32(osd->touch + 0x534) != 0);
}

void layer_close(void)
{
    if (!open_) return;
    show(under);
    arrow(false);
    /* letting go of the key that closed the screen is not for the app underneath */
    for (uint32_t t0 = layer_ms(), quiet = t0; layer_ms() - quiet < 100 && layer_ms() - t0 < 1500; os->rest(1)) {
        pump();
        if (anything_down()) quiet = layer_ms();
    }
    open_ = false;
    uint32_t was = layer_lock();
    --hub->screens;
    layer_unlock(was);
    for (int i = 0; i < nkept; ++i) os->send_event(&kept[i]);
    nkept = 0;
}
