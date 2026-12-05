# Third-party notices

Zelda3 RGDS is based on the original Zelda3 reimplementation, the dual-screen adaptation and the original RG DS port. The root [LICENSE](LICENSE) preserves the existing MIT grant for project code. The terms of individual components and artwork remain separate.

| Component | Scope and terms |
| --- | --- |
| [snesrev/zelda3](https://github.com/snesrev/zelda3) | Original reimplementation; MIT, Copyright (c) 2022 snesrev and (c) 2021 elzo_d. The [complete upstream license and Opus attribution](docs/licenses/zelda3-upstream.txt) are retained locally. |
| [samyost1/zelda3-android](https://github.com/samyost1/zelda3-android/tree/dual-screen) | Dual-screen implementation, historically pinned at `4c9aeb8`. No separate license file was identified at the root of the reviewed dual-screen branch; do not infer a new grant for separately contributed components. |
| `u/Haseoweasel` | Original RG DS adaptation; preserve the attribution. |
| [Opus 1.3.1](https://opus-codec.org/) | Vendored stripped decoder; [full copyright, BSD-style redistribution conditions and patent notices](source/third_party/opus-1.3.1-stripped/COPYING). |
| zfast CRT | Greg Hogan (SoltanGris42), Copyright (C) 2017. GPL-2.0-or-later; [shader source and notice](packaging/bananaos/shaders/zfast_crt.glsl), [GPL-2.0 text](packaging/bananaos/licenses/GPL-2.0.txt). |
| [SDL2](https://www.libsdl.org/) | Firmware-provided runtime library; upstream zlib license. |
| Generated GL loader | Retained from the source lineage at `source/third_party/gl_core/`; component-specific attribution should be checked if redistributed independently. |

## Packaging and artwork

The packaging script explicitly includes the root license, Opus notice and GPL text. Original game data is prepared locally using the player's own US SNES ROM (`zelda3.sfc`) and the bundled BPS patch. The package is intended to exclude the ROM, extracted asset file and player saves.

The game, game artwork and trademarks belong to their respective owners, including Nintendo. The existing BPS patch, generated second-screen art tables, icon and screenshots are not relicensed by the MIT grant. Their provenance and applicable redistribution permissions must be considered separately. This notice records source attribution and is not an independent audit of a released ZIP or blanket legal clearance.
