<p align="center">
  <img src="branding/icon.png" alt="Zelda3 RGDS icon" width="112" />
</p>

<h1 align="center">Zelda3 RGDS</h1>

<p align="center">A native dual-screen reimplementation of The Legend of Zelda: A Link to the Past for the Anbernic RG DS Plus and original RG DS (experimental) running Banana OS.</p>
<p align="center"><em>Explore Hyrule on the top screen. Manage your gear, items and maps on the touchscreen below.</em></p>

<p align="center">
  <a href="#compatibility"><img src="branding/readme/device.svg" alt="RG DS Plus" /></a>
  <img src="branding/readme/platform.svg" alt="Banana OS · ARM64" />
  <img src="branding/readme/screens.svg" alt="Dual-screen" />
  <a href="#license"><img src="branding/readme/license.svg" alt="MIT code" /></a>
</p>

<p align="center">
  <a href="https://github.com/Luiz-Wendland/zelda3-rgds/releases/latest/download/zelda3-rgds-prebuilt.zip"><img src="branding/readme/download.svg" alt="Download the latest prebuilt ZIP" width="218" /></a>
  <a href="docs/installation.md"><img src="branding/readme/install.svg" alt="Installation guide" width="218" /></a>
  <a href="docs/controls.md"><img src="branding/readme/controls.svg" alt="Controls guide" width="218" /></a>
</p>

<p align="center">
  <a href="https://github.com/Luiz-Wendland/zelda3-rgds/releases">Releases</a> ·
  <a href="CHANGELOG.md">Changelog</a> ·
  <a href="docs/building.md">Building</a> ·
  <a href="https://github.com/Luiz-Wendland/zelda3-rgds/issues">Report an issue</a>
</p>

| Upper screen — Gameplay | Lower screen — Overworld map |
| :---: | :---: |
| ![A Link to the Past gameplay on the upper display](docs/screenshots/gameplay.png) | ![Interactive overworld map on the lower display](docs/screenshots/map.png) |

<p align="center"><sub>Both displays were captured together on an RG DS Plus running Banana OS.</sub></p>

Built on the original [Zelda3 reimplementation](https://github.com/snesrev/zelda3), the [dual-screen Android/Linux adaptation](https://github.com/samyost1/zelda3-android) and the original RG DS port by `u/Haseoweasel`.

## Features

| **A dedicated second screen** | **Classic presentation** |
| --- | --- |
| Touch-friendly gear, inventory, overworld and dungeon map tabs. | 4:3 gameplay, integer-scaled interface, optional CRT filter and toggleable top-screen HUD. |

| **Controls your way** | **Local game preparation** |
| --- | --- |
| In-game button remapping, Turbo, and saved custom bindings. | Generate the game asset file on launch using your own US SNES ROM. |

## Download and installation

| Banana OS · RG DS Plus | |
| --- | --- |
| **[Download zelda3-rgds-prebuilt.zip](https://github.com/Luiz-Wendland/zelda3-rgds/releases/latest/download/zelda3-rgds-prebuilt.zip)** | Prebuilt ARM64 package |
| [SHA256SUMS](https://github.com/Luiz-Wendland/zelda3-rgds/releases/latest/download/SHA256SUMS) | Verify the ZIP checksum |
| [Release notes and older versions](https://github.com/Luiz-Wendland/zelda3-rgds/releases) | Changes and previous builds |

**Required:** your own legally obtained US SNES ROM of The Legend of Zelda: A Link to the Past.

1. Download and extract the prebuilt ZIP.
2. Copy the launcher and game files into Banana OS Ports using the installation guide.
3. Place the ROM at `/data/roms/ports/zelda3/rom/zelda3.sfc`.
4. Launch **Zelda3** from the Ports menu.

The launcher creates the asset file locally when needed. No compilation is required for the prebuilt package. No ROM download is provided.

For exact file paths and update instructions, see the [installation guide](docs/installation.md). Keep your existing ROM, settings and saves when updating.

## Compatibility

Tested on the **Anbernic RG DS Plus running Banana OS** (retested on the Plus on 2026-12-29 after the independence cleanup). The current release presents the game in its original 4:3 aspect ratio. The CRT filter is optional. Original **RG DS (640×480 per panel)** support is experimental and unverified on hardware. Use the same Banana OS ZIP. 

## Screenshots

| Gear | Items | Dungeon map |
| :---: | :---: | :---: |
| ![Equipment and progress](docs/screenshots/gear.png) | ![Touch inventory](docs/screenshots/items.png) | ![Dungeon floor map](docs/screenshots/dungeon.png) |

| Settings | Button remapping |
| :---: | :---: |
| ![Display settings](docs/screenshots/settings.png) | ![Button remapping and Turbo](docs/screenshots/remap.png) |

[View all device captures](docs/screenshots/).

## Development

### Build inputs and independence

This repository is self-contained for maintenance. A build uses only the sources here plus an AArch64 cross toolchain with Banana OS SDL2 headers (`SDK_DIR`). No private repository, submodule, sibling checkout or pre-generated file is required. The private `rgds64` and `dobra-rgds` projects are not used, so ownership can be transferred without them. The game reads a player-supplied ROM at runtime, never at build time.

See the [source build guide](docs/building.md) for the ARM64 toolchain and packaging commands. The toolchain and SDL2 come from public sources (distro cross packages or the Bootlin release, and SDL2 2.32.x); no private or machine-specific SDK is required. [Contributing](CONTRIBUTING.md) describes how to report problems and submit changes. The host panel geometry test in tests/panel_geometry.py does not replace testing on real hardware.

## Credits

- [`snesrev/zelda3`](https://github.com/snesrev/zelda3) — original reimplementation.
- [`samyost1/zelda3-android`](https://github.com/samyost1/zelda3-android) — dual-screen implementation (`dual-screen`, commit `4c9aeb8`).
- `u/Haseoweasel` (`r/rgds`) — original RG DS port.

Additional attribution and full notices: [third-party notices](THIRD_PARTY_NOTICES.md).

## License

The repository's original project-code grant is [MIT](LICENSE). Upstream and third-party components retain their respective terms, including the GPL-2.0-or-later CRT shader and Opus. See [third-party notices](THIRD_PARTY_NOTICES.md) for exact attribution, license files and remaining provenance questions.

The Legend of Zelda: A Link to the Past belongs to Nintendo. This is an unofficial fan project, not affiliated with Nintendo or Anbernic. Game content, artwork and trademarks are not licensed by the port's code license. See the notices for component and artwork provenance.
