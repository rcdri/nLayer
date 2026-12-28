# How nLayer works

## The hub
The first nLayer program puts a small block into TI-OS's heap: the `Hub` and a copy of the code in `src/hub.c`. In TI-OS's `get_event`, right
behind the place where an event has been received, two instructions (`mov r5, r0`, `mov r0, r4`) become a jump to that copy. It hands each event to
every program and then goes on in TI-OS. The hub belongs to no program, so any of them can be unloaded, the first one, too. The next program
finds it by that jump. It stays until the calculator restarts (about 500 bytes).

The code runs from a copy, so it may call nothing outside itself; `tools/check_hub.py` looks at that in every build.

Whoever changes a struct in `src/hub.h` has to raise `HUB_VERSION`: programs with different ones refuse to run together.

## Unloading
`layer_quit()` sets a flag. At the next event the program waits for its task to come back (a second at most, then it looks again with each
event, so that a slow `tick` does not hold up TI-OS), takes its patches off the screen, calls `stop` and marks
itself as gone. The hub frees its memory when no event is being looked at any more. TI-OS's tasks are never deleted: they wait in the hub's code,
with their stacks, for the next program that wants one with that priority and no larger a stack. So what does not come back is one stack for each kind.

Opening another build (another version, or other code: a checksum tells) asks the old one to leave first.

## Screens
While a screen is open, TI-OS's GUI task is inside `layer_input()`. That calls TI-OS's own `get_event` whenever an event is there, and once
every 300 ms one that it has sent itself. So all other hooks in there do their work, whoever they belong to, and TI-OS does not
think that it is busy (it would show its clock). Events that are neither keys nor the pad, and Ctrl and Shift, go back to TI-OS when the
screen closes.

## The display
TI-OS draws into a picture in memory, a DMA copies it to the display 10 times a second. The DMA does not see the data cache, and TI-OS cleans nothing
for it. So everything that nLayer reads or writes there is written back and thrown out of the cache at once.

## Layers with a place
TI-OS writes down which view it shows (home, document, Scratchpad, page sorter, file browser) before it paints the first pixel of it, and paints whole
pictures. So a patch with `where` only has to stop: the new picture covers it, nothing has to be put back. It appears only while TI-OS's GUI task
waits for an event, never in a half painted picture. Once it is there it stays while TI-OS is busy, too (reading all folders, say), until the view or the
number of open menus changes. It is looked at every 10 ms, because TI-OS paints everything anew for each arrow key.

When a menu or dialog opens, TI-OS darkens the picture to about 15/16 and puts the menu on it. For `behind`, nLayer keeps the picture from before each key
or click: where the new one is not just a darker copy, there is the menu. When a menu opens a second one, the patch may disappear altogether.

Clicks and keys for a patch are taken out where the hub gets TI-OS's events, in its GUI task, before TI-OS sees them; so is the letting go that belongs to
them. An edge of the pad is an arrow key to TI-OS; within 0.7 s of moving the pointer it counts as a click, as in a popup.

## Tasks and the C library
Ndless's system call handler keeps its return address in two global words, so two tasks must not be in it at once. `src/direct.c` therefore calls
TI-OS's functions directly for memory, files and folders.

## Another version of TI-OS
`src/tios.c` has one table for each build: functions, data, and the first instructions of each function to recognise it by.
`tools/probe` finds them: somebody with such a calculator opens `nlayer-probe.tns` once, which changes nothing, and sends back
`nlayer-report.tns` from My Documents, a text file. Its lines are: the address on the CX II-T, who uses it, `x1` for one exact match (or how
many words are right at the best place), and the address there. `patterns.inc` is made by `mkpatterns.py`.
