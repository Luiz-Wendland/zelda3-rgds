# Changelog

## v1.0.1 (2026-11-29)

- Use the 4:3 game view on the RG DS Plus. The widescreen setting has been removed, and legacy aspect-ratio overrides are ignored.
- Remap Turbo alongside the 12 game controls. The recommended INI binds Turbo to R2, and the remap panel shows the fixed F + Start exit shortcut.
- Fix held inputs during remapping, swap conflicting bindings, and save changes to the active INI while preserving custom button combinations.
- Fix bottom-screen frame seams, inventory selection after rearranging the top inventory, and map touches after leaving a dungeon. Overworld zoom now responds to its own button.
- Load the ROM and BPS patch directly from their installation folders, with fallback to legacy flat paths.
- Include the project, Opus and CRT shader license notices in the prebuilt ZIP. Package only the listed distribution files.

## v1.0.0 (2026-11-29)

- Initial release for Anbernic RG DS Plus running Banana OS (`aarch64`).
- Native dual-screen port: game on the top screen, touchscreen interface on the bottom screen.
- Bottom-screen tabs: GEAR, ITEMS, MAP and SETTINGS, with button remapping.
- Top screen: 4:3, passthrough shader and optional CRT filter (off by default).
- Game assets are generated locally from a US `zelda3.sfc` ROM; no ROM or extracted game data is included.
- Clean exit with `F + Start`.
- Packaging defaults: launcher, shaders, BPS patch and `zelda3.ini`.
