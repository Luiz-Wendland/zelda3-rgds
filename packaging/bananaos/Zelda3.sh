#!/bin/sh

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
GAME_DIR="$SCRIPT_DIR/zelda3"

cd "$GAME_DIR" || exit 1

chmod +x ./zelda3-redesign 2>/dev/null

if [ ! -f ./zelda3_assets.dat ]; then
    ROM_FILE=""
    if [ -f ./rom/zelda3.sfc ]; then
        ROM_FILE="./rom/zelda3.sfc"
    elif [ -f ./zelda3.sfc ]; then
        ROM_FILE="./zelda3.sfc"
    fi

    BPS_FILE=""
    if [ -f ./assets/zelda3_assets.bps ]; then
        BPS_FILE="./assets/zelda3_assets.bps"
    elif [ -f ./zelda3_assets.bps ]; then
        BPS_FILE="./zelda3_assets.bps"
    fi

    if [ -z "$ROM_FILE" ] || [ -z "$BPS_FILE" ]; then
        echo "Missing zelda3_assets.dat (or rom/zelda3.sfc + assets/zelda3_assets.bps)"
        exit 1
    fi

    if [ -x ./tools/bps_apply ]; then
        ./tools/bps_apply "$ROM_FILE" "$BPS_FILE" ./zelda3_assets.dat || exit 1
    else
        if [ ! -f ./zelda3.sfc ]; then
            ln -sf "$ROM_FILE" ./zelda3.sfc 2>/dev/null || cp "$ROM_FILE" ./zelda3.sfc
        fi
        if [ ! -f ./zelda3_assets.bps ]; then
            ln -sf "$BPS_FILE" ./zelda3_assets.bps 2>/dev/null || cp "$BPS_FILE" ./zelda3_assets.bps
        fi
    fi
fi

# BananaOS turns off the lower backlight for ports; turn it back on.
PANEL_OFF=/run/banana/panel-off
if [ -r "$PANEL_OFF" ] && IFS= read -r backlight < "$PANEL_OFF"; then
    case "$backlight" in
        /sys/class/backlight/*)
            printf '0\n' > "$backlight/bl_power" 2>/dev/null
            rm -f "$PANEL_OFF"
            ;;
    esac
fi

export ZELDA3_SECOND_SCREEN=1

exec ./zelda3-redesign
