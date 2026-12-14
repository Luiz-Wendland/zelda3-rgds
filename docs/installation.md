# Installation

Requires a US `zelda3.sfc` ROM of *The Legend of Zelda: A Link to the Past*. Game assets are generated locally on launch. No ROM or extracted game data is included.

## Prebuilt Release (Anbernic RG DS Plus and original RG DS / Banana OS)

**Original RG DS (experimental, unverified on hardware).** Use the same package and folder layout. The lower screen uses 2× sprites at 640×480. Check that the inventory fits and taps select the correct items.

1. Download `zelda3-rgds-prebuilt.zip` from [Releases](https://github.com/Luiz-Wendland/zelda3-rgds/releases) and extract it.
2. Copy `Zelda3.sh` to `/data/roms/ports/Zelda3.sh`.
3. Copy `zelda3-redesign`, `zelda3.ini`, `assets/`, `rom/`, and the three shader files into `/data/roms/ports/zelda3/`. The bundled `zelda3.ini` contains the recommended RG DS Plus settings, including Turbo on R2.
4. Place your US ROM at `/data/roms/ports/zelda3/rom/zelda3.sfc` (or place a pre-generated `zelda3_assets.dat` at `/data/roms/ports/zelda3/zelda3_assets.dat`).
5. Launch **Zelda3** from the Ports menu in Banana OS.

## Updating an existing installation

Close the game, then replace `Zelda3.sh`, `zelda3-redesign`, and the three shader files. Copy the bundled `zelda3.ini` only if you want to restore the recommended defaults. Keep your existing INI, ROM, and `saves/` folder to retain your settings and progress.

## Notes

- On launch, `Zelda3.sh` restores the lower screen backlight if needed, exports `ZELDA3_SECOND_SCREEN=1`, and uses `assets/zelda3_assets.bps` with your `rom/zelda3.sfc` if `zelda3_assets.dat` is not already present.
- Settings changes are saved to the active INI, normally `zelda3.ini` or `zelda3.user.ini` if present.
