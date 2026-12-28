# nLayer

A library for TI-Nspire CX II programs that live beside TI-OS instead of taking its place: they stay loaded, draw over whatever TI-OS
shows, open popups on a hotkey or in a hot corner, and work in the background. By rcdri.

```c
#include "layer_draw.h"

static void popup(void)
{
    if (!layer_open()) return;                                          /* keeps TI-OS's picture, takes the keys */
    layer_panel(60, 80, 200, 72, 10, LAYER_RGB(24, 26, 32), 240, 90);
    layer_text(&layer_medium, 76, 92, "Hello from nLayer", LAYER_RGB(255, 255, 255), 0);
    layer_show();
    while (layer_input(10000).what == LAYER_NOTHING) {}
    layer_close();                                                      /* everything as it was */
}
static void start(void) { layer_hotkey(LAYER_KEY_CTRL_DOC, LAYER_CTRL, popup); }

int main(void)
{
    static const LayerApp app = {.id = LAYER_ID('h', 'e', 'l', 'o'), .name = "Hello", .version = "1", .start = start};
    return layer_main(&app);
}
```

## What it does

* **Popups and screens** over any TI-OS app: `layer_open`, `layer_input`, `layer_show`, `layer_close`. TI-OS's tasks and all other
  resident programs go on meanwhile. When TI-OS goes to sleep or a computer wants a file, `layer_input` says `LAYER_LEAVE`.
* **Patches**: something that is always there, like a clock or a progress line (`layer_patch`).
* **Layers with a place**: a patch can belong to one screen, say `.where = LAYER_HOME`, and is gone as soon as a document, the Scratchpad or the
  file browser opens. With `.behind = true` TI-OS's menus and dialogs lie on top of it, and it gets darker with the page.
* **Layers to use**: `.click` gets the clicks on a patch, `.key` the keys after one, `layer_over` tells what is under the pointer. What a layer
  does not want goes to TI-OS as always.
* **Hotkeys** anywhere in TI-OS (`layer_hotkey`), a **hot corner** (`layer_corner`), or every event (`LayerApp.event`).
* **A task of its own** for each program (`LayerApp.tick`), in which files and `malloc` work, too.
* **Unloading** (`layer_quit`): the memory comes back. Opening a new build replaces the one that runs, without a restart.
* **Several programs at once.** nTune, nDrive and nTabs are made with it. It uses another place in TI-OS than
  nKits, so the tools of nKits that stay in the background can run next to them.
* **For services** like nDrive: work goes on while a dialog or another program's screen is open (`LayerApp.nested`); TI-OS's own question box
  (`layer_ask`), the free space (`layer_storage`), and keeping the calculator awake.
* **A program with its own input** gets TI-OS's events as they are while its screen is open (`layer_events`).
* Drawing: rectangles, rounded panels, text in three sizes (`layer_draw.h`).

It knows **OS 6.4.0.74 on the CX II-T, the CX II** (from a report, `tools/probe`) **and the CX II CAS** (from Ndless's table of addresses; not tried yet). On any other it changes nothing and
says so. To add one, see `docs/internals.md`.

## Using it

In the `CMakeLists.txt` of a program made with [ndless-sdk-cmake](https://github.com/giraf-fe/ndless-sdk-cmake):

```cmake
list(APPEND CMAKE_MODULE_PATH ${CMAKE_SOURCE_DIR}/nlayer/cmake)
include(nLayer)
add_nspire_program(mine SOURCES main.c NAME "mine" GENZEHN_FLAGS --240x320-support true --uses-lcd-blit false GC_SECTIONS)
layer_program(mine)
```

`include/layer.h` describes every function. The rules that matter:

* `tick` runs in the program's own task, everything else in TI-OS's GUI task. Screens belong there, patches in `tick`. From `tick`,
  `layer_call(fn, arg)` has something done in the GUI task.
* In `tick` use the C library and nLayer, nothing else of Ndless's: its system calls cannot be made from two tasks.
* Free in `stop` what you got from `malloc`, and close your files. A `LayerPatch` must be `static`.

Examples: `examples/hello.c`, the smallest popup, `examples/home.c`, a clock and stopwatch with buttons on the home screen, `examples/note.c`, a note there to type in, and `examples/clock.c`, a clock over TI-OS with a stopwatch, hot corner and hotkey.
To build them: `cmake -S . -B build -G Ninja -DCMAKE_TOOLCHAIN_FILE=... -DCMAKE_PREFIX_PATH=...` as for any program with that SDK.

## Tests

`tests/emu.py` runs in [firebird-agentic](https://github.com/rcdri/firebird-agentic): popups over TI-OS's apps, two programs at once, unloading and updating, the corner,
copying files with a popup open, standby, random keys, files from two tasks at once, nTune and nDrive before and after.

## Licence

Copyright (C) 2026 rcdri. [Mozilla Public License 2.0](LICENSE): programs that use nLayer may have any licence, changes to nLayer's own files
stay open. The font is Inter (SIL Open Font License, `fonts/Inter-OFL.txt`).
