#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BIN_PATH="${BIN_PATH:-$ROOT_DIR/source/build/zelda3-redesign}"
OUT_ZIP="${OUT_ZIP:-$ROOT_DIR/zelda3-rgds-prebuilt.zip}"

if [ ! -f "$BIN_PATH" ] || [ ! -x "$BIN_PATH" ]; then
  echo "Missing built binary: $BIN_PATH (run scripts/build.sh first or set BIN_PATH=...)" >&2
  exit 1
fi

python3 - "$ROOT_DIR" "$BIN_PATH" "$OUT_ZIP" <<'PY'
from pathlib import Path
import stat
import sys
from zipfile import ZIP_DEFLATED, ZipFile, ZipInfo

root, binary, output = map(Path, sys.argv[1:])
root = root.resolve()
package = root / "packaging" / "bananaos"

# Keep the release independent of ROMs, saves, and local files in the package tree.
files = [
    (package / "Zelda3.sh", "Zelda3.sh"),
    (package / "zelda3.ini", "zelda3.ini"),
    (package / "assets/zelda3_assets.bps", "assets/zelda3_assets.bps"),
    (package / "rom/PUT_zelda3.sfc_HERE.txt", "rom/PUT_zelda3.sfc_HERE.txt"),
    (package / "shaders/zelda3-passthrough.glsl", "zelda3-passthrough.glsl"),
    (package / "shaders/zfast-crt.glslp", "zfast-crt.glslp"),
    (package / "shaders/zfast_crt.glsl", "zfast_crt.glsl"),
    (root / "LICENSE", "LICENSE"),
    (root / "THIRD_PARTY_NOTICES.md", "THIRD_PARTY_NOTICES.md"),
    (root / "docs/licenses/zelda3-upstream.txt", "licenses/Zelda3-upstream.txt"),
    (root / "source/third_party/opus-1.3.1-stripped/COPYING", "licenses/Opus.txt"),
    (package / "licenses/GPL-2.0.txt", "licenses/GPL-2.0.txt"),
]
for source, _ in files:
    if not source.is_file() or source.resolve() != source:
        sys.exit(f"Missing or linked distribution file: {source}")

with ZipFile(output, "w") as archive:
    for source, name in [(binary, "zelda3-redesign"), *files]:
        mode = 0o755 if name in {"zelda3-redesign", "Zelda3.sh"} else 0o644
        entry = ZipInfo(name)
        entry.create_system = 3
        entry.external_attr = (stat.S_IFREG | mode) << 16
        archive.writestr(entry, source.read_bytes(), compress_type=ZIP_DEFLATED)
PY

echo "Packaged: $OUT_ZIP"
