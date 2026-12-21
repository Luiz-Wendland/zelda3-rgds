#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
SDK_DIR="${SDK_DIR:-${SDK:-${BANANA_NATIVE_PORTS_BUILD:-$HOME/dev/banana-native-ports/build}}}"
CC="${CC:-$SDK_DIR/bootlin/bin/aarch64-linux-gcc}"
OUT_DIR="${OUT_DIR:-$SCRIPT_DIR/build}"

if [ ! -x "$CC" ]; then
  echo "Error: aarch64-linux-gcc not found at: $CC" >&2
  echo "Set SDK_DIR=/path/to/banana-native-ports/build (or CC=/path/to/aarch64-linux-gcc)." >&2
  exit 1
fi

CFLAGS="-O2 -Wno-unused-result -Wno-unused-but-set-variable -I$SCRIPT_DIR -I$SDK_DIR/sdl-sdk/headers/include -DSYSTEM_VOLUME_MIXER_AVAILABLE=0"

SRCS=(
  snes/apu.c
  snes/cart.c
  snes/cpu.c
  snes/dma.c
  snes/dsp.c
  snes/input.c
  snes/ppu.c
  snes/snes.c
  snes/snes_other.c
  snes/spc.c
  snes/tracing.c
  src/ancilla.c
  src/attract.c
  src/audio.c
  src/config.c
  src/dungeon.c
  src/ending.c
  src/glsl_shader.c
  src/hud.c
  src/load_gfx.c
  src/main.c
  src/messaging.c
  src/misc.c
  src/nmi.c
  src/opengl.c
  src/overlord.c
  src/overworld.c
  src/platform/linux/second_screen_sdl.c
  src/player.c
  src/player_oam.c
  src/poly.c
  src/second_screen.c
  src/select_file.c
  src/spc_player.c
  src/sprite_main.c
  src/sprite.c
  src/tagalong.c
  src/tile_detect.c
  src/util.c
  src/zelda_cpu_infra.c
  src/zelda_rtl.c
  third_party/gl_core/gl_core_3_1.c
  third_party/opus-1.3.1-stripped/opus_decoder_amalgam.c
)

mkdir -p "$OUT_DIR/obj"
OBJS=()
for s in "${SRCS[@]}"; do
  obj="$OUT_DIR/obj/${s%.c}.o"
  mkdir -p "$(dirname "$obj")"
  $CC $CFLAGS -c "$SCRIPT_DIR/$s" -o "$obj"
  OBJS+=("$obj")
done

$CC "${OBJS[@]}" -o "$OUT_DIR/zelda3-redesign" \
  -L"$SDK_DIR/sdl-sdk/runtime/usr/lib" -Wl,-rpath,/usr/lib -l:libSDL2-2.0.so.0 -lm

echo "Built: $OUT_DIR/zelda3-redesign"
