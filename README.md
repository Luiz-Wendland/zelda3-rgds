<p align="center">
  <img src="branding/icon.png" alt="Zelda3 RGDS" width="128" />
</p>

<h1 align="center">Zelda3 RGDS</h1>

<p align="center">
  A native dual-screen port of The Legend of Zelda: A Link to the Past for the Anbernic RG DS Plus running Banana OS.
</p>

<p align="center">
  <a href="https://github.com/Luiz-Wendland/zelda3-rgds/releases">Download</a> ·
  <a href="docs/installation.md">Installation</a> ·
  <a href="docs/controls.md">Controls</a> ·
  <a href="docs/building.md">Building</a>
</p>

## Features

- Dual-screen support.
- Interactive overworld and dungeon maps.
- Touchscreen inventory and item selection.
- Equipment and progress tracking.
- Integer-scaled UI.
- 4:3 presentation with an optional CRT filter.
- Toggleable top-screen HUD.
- In-game button remapping.

| Gameplay (top screen) | Map (bottom screen) |
| :---: | :---: |
| ![Gameplay](docs/screenshots/gameplay.png) | ![Map](docs/screenshots/map.png) |

Both screens were captured together on an RG DS Plus running Banana OS.

## Screenshots

| Gear | Items | Dungeon |
| :---: | :---: | :---: |
| ![Gear](docs/screenshots/gear.png) | ![Items](docs/screenshots/items.png) | ![Dungeon](docs/screenshots/dungeon.png) |

| Settings | Button remapping |
| :---: | :---: |
| ![Settings](docs/screenshots/settings.png) | ![Button remapping with Turbo on R2](docs/screenshots/remap.png) |

## Compatibility

Tested on the RG DS Plus running Banana OS. Other devices and firmware are currently untested.

## Installation

Download the prebuilt package from [Releases](https://github.com/Luiz-Wendland/zelda3-rgds/releases/latest). See the [changelog](CHANGELOG.md) for version-specific fixes.

Requires a US SNES ROM of A Link to the Past. Game assets are generated locally on launch.

No ROM or extracted game data is included.

See the [installation guide](docs/installation.md) for instructions.

## Credits

- [`snesrev/zelda3`](https://github.com/snesrev/zelda3) — original reimplementation.
- [`samyost1/zelda3-android`](https://github.com/samyost1/zelda3-android) — dual-screen implementation (`dual-screen`, commit `4c9aeb8`).
- `u/Haseoweasel` (`r/rgds`) — original RG DS port.
