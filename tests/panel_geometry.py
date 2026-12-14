"""Host smoke test of the SDL layout math, without SDL or retail assets."""
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
source = (root / "source/src/platform/linux/second_screen_sdl.c").read_text()
start = source.index("static bool in_rect(")
hit_test = source[start:source.index("\n}", start) + 2]
scale_start = source.index("u = (W < H ? W : H)")
scale = source[scale_start:source.index(";", source.index("ss = (W", scale_start)) + 1]
assert source.count(scale) == 2, "Check both initialization and renderer rebuild"
assert "handle_tap(e->tfinger.x * W, e->tfinger.y * H)" in source
fixture = """
#include <assert.h>
#include <stdbool.h>
typedef struct { float x, y, w, h; } RectFS;
""" + hit_test + """
static void check(int W, int H, int expected) {
  float u;
  int ss;
  """ + scale + """
  assert(ss == expected);
  assert(u * 720 > H - 0.01 && u * 720 < H + 0.01);
  RectFS corner = {W - 16*ss, H - 16*ss, 16*ss, 16*ss};
  assert(in_rect(&corner, 0.99f * W, 0.99f * H));
  assert(!in_rect(&corner, 0.5f * W, 0.5f * H));
  assert(!in_rect(&corner, W, H));
}
int main(void) { check(640, 480, 2); check(1024, 768, 3); }
"""
with tempfile.TemporaryDirectory() as temp:
    binary = Path(temp) / "panel"
    subprocess.run(["cc", "-std=c11", "-Wall", "-Werror", "-x", "c", "-", "-o", binary],
                   input=fixture, text=True, check=True)
    subprocess.run([binary], check=True)
print("PASS: panel scale and hit testing at 640x480 and 1024x768")
