/* nLayer: programs that live beside TI-OS instead of in place of it (TI-Nspire CX II, Ndless).
 *
 * Copyright (C) 2026 rcdri
 * This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of
 * the MPL was not distributed with this file, You can obtain one at https://mozilla.org/MPL/2.0/.
 *
 * A program describes itself in a LayerApp and hands that to layer_main(). From then on it stays loaded,
 * TI-OS goes on as before, and the functions below are called:
 *
 *   in TI-OS's own GUI task     start, open, event, stop, hotkeys and layer_call(): short, please, TI-OS
 *                               waits meanwhile. Screens (layer_open) belong here.
 *   in a task of the program    tick: may take its time and wait. Patches (layer_patch) belong here.
 *
 * Files, folders and malloc work in both. Nothing else of Ndless's library may be used in tick. */
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

struct s_ns_event;

#define LAYER_W 320
#define LAYER_H 240
#define LAYER_ID(a, b, c, d) ((uint32_t)(a) << 24 | (uint32_t)(b) << 16 | (uint32_t)(c) << 8 | (uint32_t)(d))

/* ------------------------------------------------------------------------------------- the program */
typedef struct {
    uint32_t id;                    /* LAYER_ID('m','i','n','e'): one copy of each runs */
    const char *name;               /* for message boxes */
    const char *version;            /* opening another version, or another build, replaces the one that runs */
    void (*start)(void);            /* once, when it has become resident */
    void (*open)(void);             /* the user has opened the program's file. Not when Ndless starts it by itself */
    bool (*event)(struct s_ns_event *e);    /* every event of TI-OS's; true: TI-OS is not to have it */
    void (*tick)(void);             /* in the program's own task */
    unsigned tick_ms;               /* pause between two of them; 0: 100 */
    unsigned stack;                 /* of that task, in bytes; 0: 8192 */
    bool background;                /* false: tick goes before TI-OS's GUI, so be brief. true: only when that has nothing to do */
    void (*stop)(void);             /* it is about to be unloaded: close files, free what malloc gave */
} LayerApp;                         /* what is not needed may be NULL */

int layer_main(const LayerApp *app);        /* from main(): "return layer_main(&app);" */
bool layer_supported(void);                 /* is this a TI-OS that nLayer knows? */
void layer_quit(void);                      /* unload the program and give its memory back, as soon as possible */
bool layer_quitting(void);                  /* for a tick that takes long: come back if this is true. Until it does the program stays loaded */

/* ------------------------------------------------------------------------------- keys, time, tasks */
enum { LAYER_SHIFT = 1, LAYER_CTRL = 2 };
/* TI-OS's codes for keys without a character of their own; for the others see LayerInput.ch, or docs/keys.md.
 * With Ctrl many keys have another code. */
enum {
    LAYER_KEY_LEFT = 0x07, LAYER_KEY_UP = 0x17, LAYER_KEY_RIGHT = 0x27, LAYER_KEY_DOWN = 0x37,
    LAYER_KEY_ENTER = 0x10, LAYER_KEY_ESC = 0x96, LAYER_KEY_TAB = 0x95, LAYER_KEY_DEL = 0x15, LAYER_KEY_MENU = 0x36,
    LAYER_KEY_DOC = 0xFE, LAYER_KEY_HOME = 0xFD,
    LAYER_KEY_CTRL_DOC = 0x7E, LAYER_KEY_CTRL_MENU = 0xCE, LAYER_KEY_CTRL_DOT = 0xFC, LAYER_KEY_CTRL_SPACE = 0xCD,
    LAYER_KEY_CTRL_CAT = 0xEE, LAYER_KEY_CTRL_FLAG = 0xF8
};
/* FN runs when that key is pressed anywhere in TI-OS, which does not get to see it. Up to 8. */
bool layer_hotkey(unsigned key, unsigned with, void (*fn)(void));

bool layer_call(void (*fn)(void *), void *arg);     /* from anywhere: FN(ARG) in TI-OS's GUI task, soon. False: 16 are waiting already */
uint32_t layer_ms(void);                            /* ms, in steps of 10; goes on from where TI-OS started, stands still in standby */
void layer_sleep(unsigned ms);                      /* let everything else run */
uint32_t layer_lock(void);                          /* nothing else runs until layer_unlock: microseconds only */
void layer_unlock(uint32_t was);

/* ---------------------------------------------------------------- a screen or popup over TI-OS
 * layer_open() keeps TI-OS's picture, starts the canvas with a copy of it and takes the keys. Draw on the
 * canvas, layer_show() it, ask for layer_input(). layer_close() puts everything back. In TI-OS's GUI task
 * only. Meanwhile TI-OS's tasks and all other resident programs go on; only the app underneath waits. */
typedef enum {
    LAYER_NOTHING,                  /* the time is up */
    LAYER_KEY,                      /* a key; arrows repeat while they are held */
    LAYER_CLICK,                    /* the pad, with TI-OS's pointer at x, y */
    LAYER_LEAVE                     /* the screen has to close now: TI-OS goes to sleep, a computer waits for it, or the user goes to another program (nTabs) */
} LayerWhat;
typedef struct {
    LayerWhat what;
    uint8_t key;                    /* TI-OS's code */
    uint16_t ch;                    /* its character, or 0 */
    bool shift, ctrl;
    int x, y;
} LayerInput;

bool layer_open(void);                      /* false: one is open already */
void layer_close(void);
bool layer_is_open(void);
uint16_t *layer_canvas(void);               /* 320 x 240, RGB565 */
const uint16_t *layer_under(void);          /* TI-OS's picture */
void layer_show(void);
LayerInput layer_input(unsigned wait_ms);
/* For a program that looks after the others, one at a time: while the screen of any nLayer program is open FN sees TI-OS's events first (true: nobody
 * else does). If it takes long: layer_pump() has the events that have come meanwhile go round. */
void layer_over_screens(bool (*fn)(struct s_ns_event *e));
void layer_pump(void);

/* -------------------------------------------------------------------- something that is always there
 * A patch lies over what TI-OS shows. Call layer_patch() again and again (in tick): DRAW gets TI-OS's own
 * pixels to draw over. Nothing happens while a screen of an nLayer program is open.
 *
 * WHERE: only there, for example LAYER_HOME, or LAYER_HOME | LAYER_BROWSER. When the user goes somewhere else the patch
 * is gone at once, and it comes back with that screen. 0: everywhere.
 * BEHIND: TI-OS's menus and dialogs cover it, and it gets darker with the rest of the picture. Otherwise it is on top of them.
 *
 * CLICK: the user has clicked on it, at IN->x, IN->y on the screen. True: that was meant for it. False: TI-OS is to have the click.
 * KEY: after a click that it took, or layer_focus(), it gets the keys, too: true if it used that one, false for TI-OS. That ends with Esc
 * (unless KEY uses it), a click somewhere else, the Home key, or when the patch goes. LAYER_KEY only.
 * Both run in TI-OS's GUI task; DRAW is called again right after them, and while the pointer moves over a patch that has a CLICK. */
enum { LAYER_HOME = 1, LAYER_DOCUMENT = 2, LAYER_SCRATCHPAD = 4, LAYER_PAGES = 8, LAYER_BROWSER = 16 };
unsigned layer_where(void);                 /* which of these TI-OS shows now; 0: unknown */
bool layer_menu(void);                      /* is a menu or dialog of TI-OS's open? */
typedef struct LayerPatch {
    int16_t x, y, w, h;
    uint8_t where;
    bool behind;
    bool (*click)(const LayerInput *in);
    bool (*key)(const LayerInput *in);
    /* nLayer's own */
    struct LayerPatch *next;
    uint16_t *under, *mine;
    void (*draw)(void);
    bool on;
    volatile bool dirty;
} LayerPatch;
bool layer_patch(LayerPatch *p, void (*draw)(void));        /* DRAW is called with the canvas functions below set to the patch */
void layer_patch_off(LayerPatch *p);                        /* take it away */
void layer_redraw(LayerPatch *p);                           /* something about it has changed: DRAW again, within 10 ms */
void layer_focus(LayerPatch *p);                            /* it gets the keys from now on; NULL: TI-OS does */
bool layer_focused(const LayerPatch *p);
bool layer_over(const LayerPatch *p, int x, int y, int w, int h);       /* is TI-OS's pointer in this part of the screen, and the patch there to be clicked? */

/* ------------------------------------------------------------------------------------- the pointer */
bool layer_pointer(int *x, int *y);         /* where TI-OS's is; false: hidden */
bool layer_finger(void);                    /* is a finger on the pad? */
/* Hot corner: call it from tick, every 10 to 30 ms. True once when the pointer has rested in the top left
 * corner for DWELL ms. PROGRESS, if not NULL: 0..256, for a sign on the screen. */
bool layer_corner(unsigned dwell, int *progress);

#ifdef __cplusplus
}
#endif
