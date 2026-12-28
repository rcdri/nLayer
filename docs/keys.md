# TI-OS's key codes

What `LayerInput.key` and `layer_hotkey()` use. Most keys also have a character (`LayerInput.ch`): use that for letters, digits and signs.

| Key | Code | | With Ctrl | Code |
|---|---|---|---|---|
| left, up, right, down | 07, 17, 27, 37 | | Doc | 7E |
| Enter (`ch` 13) | 10 | | Menu | CE |
| Return (`ch` 10) | 00 | | . | FC |
| Esc | 96 | | Space | CD |
| Tab | 95 | | Catalog | EE |
| Del | 15 | | Flag | F8 |
| Menu | 36 | | Trig | 7B |
| Doc | FE | | P | BF |
| On (home) | FD | | On | F0: always TI-OS's |

4 and pi share 72; u, v and w have other codes in upper case. Many keys with Ctrl do something in TI-OS already, which a hotkey takes away.
