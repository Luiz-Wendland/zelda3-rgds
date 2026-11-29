# Bottom-screen interface

The interface runs on the bottom screen. Sources: `source/src/second_screen.c` and `source/src/platform/linux/second_screen_sdl.c`.

- Integer scaling: `ss = 3` at 1024x768, `ss = 2` at 640x480. Sprites, text and frames use multiples of `ss`.
- Frames and panels use graphics from the game's own asset data.
- Sidebar: rupee, bomb, arrow and key counters; `Y` item slot; magic meter; heart grid.
- Tabs:
  - **GEAR:** equipment, bottles, counters, heart pieces, pendants and crystals.
  - **ITEMS:** 5x4 grid (20 slots), tap an item to equip it to `Y`; the selected item is highlighted.
  - **MAP:** overworld map with zoom and markers; dungeon floor selector.
  - **SETTINGS / REMAP:** aspect ratio (`16:9` / `4:3`), hide HUD, CRT filter (`zfast-crt`) and gamepad remapping.

All interface elements keep their touch targets.

## Technical notes

- `F + Start` sends `SIGTERM` for a clean exit.
- Game assets are generated locally from a US `zelda3.sfc` ROM via `assets/zelda3_assets.bps`; no game data is included in the repository.
