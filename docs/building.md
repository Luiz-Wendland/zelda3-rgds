# Building from Source

## Prerequisites

- `aarch64-linux-gcc` cross-compiler
- Banana OS SDL2 SDK headers and `libSDL2-2.0.so.0` (defaults to `$HOME/dev/banana-native-ports/build`; override with `SDK_DIR` or `BANANA_NATIVE_PORTS_BUILD`)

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
