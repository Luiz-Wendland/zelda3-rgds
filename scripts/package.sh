#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
PKG_DIR="$ROOT_DIR/packaging/bananaos"
BIN_PATH="${BIN_PATH:-$ROOT_DIR/source/build/zelda3-redesign}"
OUT_ZIP="${OUT_ZIP:-$ROOT_DIR/zelda3-rgds-prebuilt.zip}"

if [ ! -d "$PKG_DIR" ]; then
  echo "Missing packaging directory: $PKG_DIR" >&2
  exit 1
fi

if [ ! -x "$BIN_PATH" ]; then
  echo "Missing built binary: $BIN_PATH (run scripts/build.sh first or set BIN_PATH=...)" >&2
  exit 1
fi

ROM_MATCHES="$(find "$PKG_DIR" -iname '*.sfc' -o -iname '*.smc' -o -iname '*assets.dat*' -o -iname '*.srm' -o -iname '*.o')"
if [ -n "$ROM_MATCHES" ]; then
  echo "Refusing to package ROM/asset/save files:" >&2
  echo "$ROM_MATCHES" >&2
  exit 1
fi

python3 - "$PKG_DIR" "$BIN_PATH" "$OUT_ZIP" <<'PY'
import os, sys, zipfile

pkg_dir, bin_path, out_zip = sys.argv[1], sys.argv[2], sys.argv[3]

def add_file(zf, full_path, arcname):
    st = os.stat(full_path)
    zi = zipfile.ZipInfo(arcname)
    zi.external_attr = (st.st_mode & 0xFFFF) << 16
    with open(full_path, "rb") as f:
        zf.writestr(zi, f.read())

with zipfile.ZipFile(out_zip, "w", zipfile.ZIP_DEFLATED) as zf:
    add_file(zf, bin_path, "zelda3-redesign")
    for dirpath, _, filenames in os.walk(pkg_dir):
        for fn in sorted(filenames):
            full = os.path.join(dirpath, fn)
            rel = os.path.relpath(full, pkg_dir)
            # Flatten shaders/ into the port root alongside zelda3-redesign
            if rel.startswith("shaders" + os.sep):
                rel = os.path.basename(rel)
            add_file(zf, full, rel)
PY

echo "Packaged: $OUT_ZIP"
