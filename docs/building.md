# Building from Source

## Prerequisites

- `aarch64-linux-gcc` cross-compiler
- Banana OS SDL2 SDK headers and `libSDL2-2.0.so.0` (defaults to `/home/luiz/dev/banana-native-ports/build`)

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

To assemble `zelda3-rgds-prebuilt.zip` purely from `packaging/bananaos/` and the built `zelda3-redesign` binary (ROM-free, excluding `*.sfc`, `*.smc`, `*assets.dat*`, and `*.srm`):

```bash
bash scripts/package.sh
```
