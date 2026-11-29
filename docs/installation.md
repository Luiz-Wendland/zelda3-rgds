# Installation

Requires a US `zelda3.sfc` ROM of *The Legend of Zelda: A Link to the Past*. Game assets are generated locally on launch. No ROM or extracted game data is included.

## Prebuilt Release (Anbernic RG DS Plus / Banana OS)

1. Download `zelda3-rgds-prebuilt.zip` from [Releases](https://github.com/Luiz-Wendland/zelda3-rgds/releases) and extract it.
2. Copy `Zelda3.sh` to `/data/roms/ports/Zelda3.sh`.
3. Copy the remaining files (`zelda3-redesign`, `assets/`, `rom/`, `zelda3-passthrough.glsl`, `zfast-crt.glslp`, `zfast_crt.glsl`) into `/data/roms/ports/zelda3/`.
4. Place your US ROM at `/data/roms/ports/zelda3/rom/zelda3.sfc` (or place a pre-generated `zelda3_assets.dat` at `/data/roms/ports/zelda3/zelda3_assets.dat`).
5. Launch **Zelda3** from the Ports menu in Banana OS.

## Notes

- On launch, `Zelda3.sh` restores the lower screen backlight if needed, exports `ZELDA3_SECOND_SCREEN=1`, and uses `assets/zelda3_assets.bps` with your `rom/zelda3.sfc` if `zelda3_assets.dat` is not already present.
- `zelda3.ini` is optional; defaults are used if it does not exist, and Settings toggles update it automatically.
