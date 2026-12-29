# Building from Source

## Prerequisites

Both dependencies are public. Nothing private or machine-specific is required.

- An AArch64 Linux C compiler. Either the distro cross compiler (`gcc-aarch64-linux-gnu` on Debian/Ubuntu and Arch) or the public Bootlin release `aarch64--glibc--stable-2025.08-1` from <https://toolchains.bootlin.com/>. `source/BUILD.sh` looks for `$SDK_DIR/bootlin/bin/aarch64-linux-gcc`; `CC=/path/to/compiler` overrides it.
- SDL2 headers and an AArch64 `libSDL2-2.0.so.0`. Either the distro packages (`libsdl2-dev` plus the arm64 runtime package) or SDL2 built from the public source at <https://www.libsdl.org/release/> (2.32.x). `source/BUILD.sh` expects the headers in `$SDK_DIR/sdl-sdk/headers/include` and the library in `$SDK_DIR/sdl-sdk/runtime/usr/lib`.

`SDK_DIR` is required unless you happen to use the original maintainer layout (`$HOME/dev/banana-native-ports/build`, `SDK` or `BANANA_NATIVE_PORTS_BUILD`). The required layout is:

```
$SDK_DIR/bootlin/bin/aarch64-linux-gcc     (or pass CC)
$SDK_DIR/sdl-sdk/headers/include/SDL.h
$SDK_DIR/sdl-sdk/runtime/usr/lib/libSDL2-2.0.so.0
```

## Build

```bash
bash scripts/build.sh
```

By default, this invokes `source/BUILD.sh` and outputs the `aarch64` binary to `source/build/zelda3-redesign`.

Override paths with environment variables if needed:

```bash
SDK_DIR=/path/to/banana-native-ports/build OUT_DIR=/tmp/out bash scripts/build.sh
```

## Packaging

To assemble `zelda3-rgds-prebuilt.zip` with the built `zelda3-redesign` binary, the listed Banana OS distribution files, and the license notices, run the packaging script. The ZIP excludes ROMs, extracted assets, and saves.

```bash
bash scripts/package.sh
```
