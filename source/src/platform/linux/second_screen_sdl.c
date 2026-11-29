// SDL second screen: Linux/desktop frontend, compiled only in the make
// build (the Android build uses second_screen_sdl_stub.c instead).
// SDL version of the second screen (MinimapView.java) for dual-screen linux
// handhelds: map with follow-cam, dungeon automap, touch items/gear/settings,
// all drawn from art generated out of zelda3_assets.dat (see second_screen.c).
//
// Enabled with ZELDA3_SECOND_SCREEN=1. The window opens fullscreen on the
// second display when there is one; ZELDA3_SECOND_SCREEN_DISPLAY=n picks a
// display and ZELDA3_SECOND_SCREEN_TITLE overrides the window title for
// systems that route windows by title. Software renderer so it can't fight
// the game's GL context.
#include <SDL.h>
#include <errno.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../config.h"
#include "../../types.h"                 // uint8/uint16 for the tables header
#include "../../second_screen_tables.h"  // kIconCount/kIconCols/kGlyphCount/kGlyphCols
#include "ss_sheets.h"             // generated cell indices for icons/glyphs/letters
#include "ss_textures.h"           // baked theme background tiles (menu/parchment/stone)

// API provided by second_screen.c
int  SS_GetLinkX(void);
int  SS_GetLinkY(void);
int  SS_GetArea(void);
int  SS_GetModule(void);
bool SS_IsIndoors(void);
void SS_ReadSram(uint8_t *out, int n);
int  SS_GetEquippedSlot(void);
int  SS_GetDungeon(void);
bool SS_GetIndoorExit(int *out);
void SS_ReadDungFlags(uint8_t *out, int n);
bool SS_RenderIconSheet(uint32_t *px);
bool SS_RenderGlyphSheet(uint32_t *px);
bool SS_RenderLetterSheet(uint32_t *px);
bool SS_RenderHudBoxSheet(uint32_t *px);
bool SS_RenderProgressPanel(uint32_t *px, bool crystals, uint8_t flags);
bool SS_RenderHeartPiece(uint32_t *px, int pieces);
bool SS_RenderWorldMap(uint32_t *px, bool dark);
bool SS_RenderLinkFace(uint32_t *px, int chunk);
int  SS_GetDungeonLayout(int palace, uint8_t *out, int cap);
bool SS_RenderDungeonFloor(int palace, int floorIdx, uint32_t *px);
bool SS_RenderMapIcons(int palace, uint32_t *px);
void SS_EquipSlot(int slot);
void SS_SetCrtFilter(bool on);
bool SS_IsCrtFilter(void);
void SS_SetHudHidden(bool hide);
bool SS_IsHudHidden(void);
void SS_ArmButtonCapture(bool arm);
int  SS_GetCapturedButton(void);
void SS_GetGamepadBindings(int *out);
void SS_SetGamepadBindings(const int *in, unsigned updates);

// palette taken from the SNES menu: deep navy field, pale blue-grey chrome,
// white text, gold only for the current selection.
#define COL(r,g,b) (0xff000000u | ((r) << 16) | ((g) << 8) | (b))
enum {
  COL_GOLD        = COL(248, 216, 120),  // selection
  COL_GOLD_DARK   = COL(168, 128, 40),
  COL_OUTLINE     = COL(8, 10, 28),
  COL_BOX         = COL(8, 10, 34),      // panel interior
  COL_BOX_BORDER  = COL(120, 160, 216),
  COL_BOX_BORDER2 = COL(208, 224, 248),
  COL_STONE_EDGE_L= COL(120, 160, 216),
  COL_STONE_EDGE_D= COL(24, 32, 72),
  COL_STONE_INSET = COL(8, 10, 34),
  COL_PLAQUE      = COL(24, 32, 72),
  COL_PLAQUE_SEL  = COL(248, 216, 120),
  COL_BG_MENU     = COL(8, 10, 28),      // solid SNES menu field (no checker)
  COL_BG_STONE    = COL(12, 16, 40),
  COL_BG_PARCH    = COL(231, 216, 171),
};

enum { TAB_MAP, TAB_ITEMS, TAB_GEAR, TAB_SETTINGS };
enum { MODE_GAME, MODE_TITLE, MODE_CINEMA };
enum { SETTING_REMAP, SETTING_HIDE_HUD, SETTING_CRT, SETTINGS_COUNT };

typedef struct { float x, y, w, h; } RectFS;

// constants ported from MinimapView
static const char *const kItemNames[20] = {
  "bow", "boomerang", "hookshot", "bombs", "mushroom",
  "firerod", "icerod", "bombos", "ether", "quake",
  "torch", "hammer", "flute", "bugnet", "book",
  "bottle", "somaria", "byrna", "cape", "mirror",
};
static const int kPendantMarks[3][3] = {   // {bit, x, y}
  {4, 3928, 1600},   // Courage - Eastern Palace
  {2, 296, 3248},    // Power   - Desert Palace
  {1, 2160, 320},    // Wisdom  - Tower of Hera
};
static const int kCrystalMarks[7][3] = {
  {2, 3960, 1600},   // Palace of Darkness
  {16, 1888, 3776},  // Swamp Palace
  {64, 208, 320},    // Skull Woods
  {32, 384, 1888},   // Thieves' Town
  {4, 3168, 3660},   // Ice Palace
  {1, 320, 3376},    // Misery Mire
  {8, 3800, 256},    // Turtle Rock
};
static const char *const kDungeonNames[14] = {
  "SEWERS", "HYRULE CASTLE", "EASTERN PALACE", "DESERT PALACE", "CASTLE TOWER",
  "SWAMP PALACE", "DARK PALACE", "MISERY MIRE", "SKULL WOODS", "ICE PALACE",
  "TOWER OF HERA", "THIEVES TOWN", "TURTLE ROCK", "GANONS TOWER",
};
static const int kDungeonBoss[14]    = {15, 15, 200, 51, 32, 6, 90, 144, 41, 222, 7, 172, 164, 13};
static const int kDungeonBossPos[14] = {   // x<<8|y of the skull inside its room (kDungMap_Tab37)
  -1, -1, 0x808, 8, 0, 8, 0x808, 8, 0x808, 0x800, 0x404, 0x808, 8, 8,
};
static const int kDotPalette[4] = {0, 1, 2, 1};  // marker blink cycle (kDungMap_Tab38)

// joypad command names + gamepad button names, in the game's orders
static const char *const kPadCmdNames[kGamepadBindingCount] = {
  "UP", "DOWN", "LEFT", "RIGHT", "SELECT", "START", "A", "B", "X", "Y", "L", "R", "TURBO",
};
static const char *const kPadButtonLabel[kGamepadBtn_Count] = {
  "A", "B", "X", "Y", "SELECT", "F", "START", "L3", "R3",
  "L1", "R1", "D UP", "D DOWN", "D LEFT", "D RIGHT", "L2", "R2",
};
// state
static SDL_Window   *ss_win;
static SDL_Renderer *ss_r;
static uint32_t      ss_winid;
static int           W, H;
// u is the layout unit (calibrated at ~1px on the old 600x450 canvas).
// ss is the integer pixel scale for original SNES sprites and glyphs:
// each source pixel becomes exactly ss screen pixels, never a fraction.
static float         u = 1.0f;
static int           ss = 3;

static SDL_Texture *tex_map[2], *tex_icons, *tex_glyphs, *tex_letters, *tex_face;
static SDL_Texture *tex_floor, *tex_mapicons;
static SDL_Texture *tex_bg_menu, *tex_bg_parch, *tex_bg_stone;
static SDL_Texture *tex_box, *tex_pend, *tex_cryst, *tex_heartpiece;
static uint32_t panel_buf[80 * 72];
static bool art_ready;

typedef struct {
  const char *name;
  int boss, floors, basements;
  uint8_t layout[16][25];
} Dungeon;
static Dungeon dungeons[14];

static int  tab = TAB_MAP;
static bool whole_map;
static int  tap_flash_slot = -1;
static uint32_t tap_flash_until;
static int  view_floor_palace = -1;
static int  view_floor_offset;
static uint32_t view_floor_touched_at;

static bool has_last_outdoor;
static int  last_out_x, last_out_y, last_out_area;

static uint8_t sram[256];
static uint8_t dung_flags[0x500];

static void rebuild_renderer(int w2, int h2);
// set on SIZE_CHANGED, handled at the top of the next Update
static bool ss_needs_rebuild;

// touch rects recomputed every draw, used by the tap handler
static RectFS map_area_r, tab_items_r, tab_gear_r, tab_map_r, tab_settings_r, y_ring_r;
static RectFS zoom_r, settings_row_r[SETTINGS_COUNT], remap_row_r[kGamepadBindingCount], remap_back_r;

// settings / remap state
static bool remap_mode;
static int  remap_arm = -1;         // row currently waiting for a button press
static uint32_t remap_arm_at;
static int  pad_controls[kGamepadBindingCount];
static bool hud_pref_applied;
static uint32_t settings_save_error_at;
static RectFS plaque_r[16];
static int    plaque_floor[16], plaque_count;
static float  grid_x, grid_y, grid_cell;

// live values snapshot for the current frame
static int cur_room, cur_floor_now, cur_palace;

static int sram8(int off) { return sram[off]; }
static int sram16(int off) { return sram[off] | (sram[off + 1] << 8); }
static int dung_flag(int room) {
  int off = room * 2;
  if (off + 1 >= (int)sizeof(dung_flags)) return 0;
  return dung_flags[off] | (dung_flags[off + 1] << 8);
}
static int bottle_level(void) {
  int sel = sram8(0x4F);
  if (sel <= 0 || sel > 4) return 0;
  int v = sram8(0x5C + sel - 1);
  return v > 7 ? 7 : v;
}
static bool slot_owned(int i) {
  return (i == 15 ? sram8(0x4F) : sram8(0x40 + i)) > 0;
}
static int mode_for_module(int m) {
  if (m <= 0x05) return MODE_TITLE;
  if (m == 0x12 || m == 0x14 || m == 0x17 || (m >= 0x18 && m <= 0x1A)) return MODE_CINEMA;
  return MODE_GAME;
}
static float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
static bool in_rect(const RectFS *r, float x, float y) {
  return x >= r->x && x < r->x + r->w && y >= r->y && y < r->y + r->h;
}

// draw primitives
static void set_color(uint32_t c) {
  SDL_SetRenderDrawColor(ss_r, (c >> 16) & 0xff, (c >> 8) & 0xff, c & 0xff, (c >> 24) & 0xff);
}
static void fill_rect(float x, float y, float w, float h, uint32_t c) {
  SDL_FRect r = {x, y, w, h};
  set_color(c);
  SDL_RenderFillRectF(ss_r, &r);
}
static void draw_frame(float x, float y, float w, float h, float t, uint32_t c) {
  int left = (int)x, top = (int)y;
  int width = (int)(x + w) - left, height = (int)(y + h) - top;
  int thickness = SDL_clamp((int)t, 1, SDL_max(1, SDL_min(width, height)));
  SDL_Rect edges[] = {
    {left, top, width, thickness},
    {left, top + height - thickness, width, thickness},
    {left, top, thickness, height},
    {left + width - thickness, top, thickness, height},
  };
  set_color(c);
  SDL_RenderFillRects(ss_r, edges, SDL_arraysize(edges));
}
// rounded-rect fill; nested insets give rounded borders
static void fill_round(float x, float y, float w, float h, float rad, uint32_t c) {
  int left = (int)x, top = (int)y;
  int width = (int)(x + w) - left, height = (int)(y + h) - top;
  if (width <= 0 || height <= 0) return;
  int radius = SDL_min((int)lroundf(rad), SDL_min(width, height) / 2);
  set_color(c);
  SDL_Rect mid = {left, top + radius, width, height - 2 * radius};
  SDL_RenderFillRect(ss_r, &mid);
  for (int i = 0; i < radius; i++) {
    float dy = radius - i - 0.5f;
    int inset = (int)lroundf(radius - sqrtf(radius * radius - dy * dy));
    SDL_Rect rows[] = {
      {left + inset, top + i, width - 2 * inset, 1},
      {left + inset, top + height - 1 - i, width - 2 * inset, 1},
    };
    SDL_RenderFillRects(ss_r, rows, SDL_arraysize(rows));
  }
}
static void fill_circle(float cx, float cy, float r, uint32_t c) {
  set_color(c);
  for (int dy = (int)-r; dy <= (int)r; dy++) {
    float dx = sqrtf(r * r - dy * dy);
    SDL_FRect seg = {cx - dx, cy + dy, dx * 2, 1};
    SDL_RenderFillRectF(ss_r, &seg);
  }
}
static void tri_up(float cx, float top, float size, uint32_t c) {
  set_color(c);
  for (int i = 0; i <= (int)size; i++) {
    float half = size * (i / size) * 0.5773f * 2.0f;  // ~equilateral
    SDL_FRect seg = {cx - half / 2, top + i, half, 1};
    SDL_RenderFillRectF(ss_r, &seg);
  }
}

// blit one cell from a sheet texture
static void draw_cell(SDL_Texture *tex, int cell, int cellpx, int cols, float x, float y, float s) {
  if (cell < 0 || !tex) return;
  SDL_Rect src = {(cell % cols) * cellpx, (cell / cols) * cellpx, cellpx, cellpx};
  SDL_FRect dst = {x, y, cellpx * s, cellpx * s};
  SDL_RenderCopyF(ss_r, tex, &src, &dst);
}
static void draw_icon(int cell, float x, float y, float s)  { draw_cell(tex_icons, cell, 16, SS_ICON_COLS, x, y, s); }
static void draw_glyph(int cell, float x, float y, float s) { draw_cell(tex_glyphs, cell, 8, SS_GLYPH_COLS, x, y, s); }

static float text_width(const char *s, float sc) {
  float w = 0;
  for (; *s; s++) w += (*s == ' ' ? 5 : 8) * sc;
  return w;
}
static void draw_text(const char *s, float x, float y, float sc) {
  static const int kDigitGlyph[10] = {
    SS_GLYPH_DIGIT0, SS_GLYPH_DIGIT1, SS_GLYPH_DIGIT2, SS_GLYPH_DIGIT3, SS_GLYPH_DIGIT4,
    SS_GLYPH_DIGIT5, SS_GLYPH_DIGIT6, SS_GLYPH_DIGIT7, SS_GLYPH_DIGIT8, SS_GLYPH_DIGIT9,
  };
  float cx = x;
  for (; *s; s++) {
    char ch = *s;
    if (ch == ' ') { cx += 5 * sc; continue; }
    if (ch >= '0' && ch <= '9') draw_glyph(kDigitGlyph[ch - '0'], cx, y, sc);
    else if (ch >= 'A' && ch <= 'Z') draw_cell(tex_letters, kSS_LetterCell[ch - 'A'], 8, SS_LETTER_COLS, cx, y, sc);
    else if (ch == '+') {
      fill_rect(cx + sc, y + 3 * sc, 6 * sc, 2 * sc, COL(255, 255, 255));
      fill_rect(cx + 3 * sc, y + sc, 2 * sc, 6 * sc, COL(255, 255, 255));
    }
    cx += 8 * sc;
  }
}
static void draw_number(int value, int digits, float x, float y, float s, bool yellow) {
  static const int kD[10]  = {SS_GLYPH_DIGIT0, SS_GLYPH_DIGIT1, SS_GLYPH_DIGIT2, SS_GLYPH_DIGIT3, SS_GLYPH_DIGIT4,
                              SS_GLYPH_DIGIT5, SS_GLYPH_DIGIT6, SS_GLYPH_DIGIT7, SS_GLYPH_DIGIT8, SS_GLYPH_DIGIT9};
  static const int kDy[10] = {SS_GLYPH_DIGIT0Y, SS_GLYPH_DIGIT1Y, SS_GLYPH_DIGIT2Y, SS_GLYPH_DIGIT3Y, SS_GLYPH_DIGIT4Y,
                              SS_GLYPH_DIGIT5Y, SS_GLYPH_DIGIT6Y, SS_GLYPH_DIGIT7Y, SS_GLYPH_DIGIT8Y, SS_GLYPH_DIGIT9Y};
  for (int i = digits - 1; i >= 0; i--) {
    draw_glyph((yellow ? kDy : kD)[value % 10], x + i * 8 * s, y, s);
    value /= 10;
  }
}

// Authentic ALttP inventory frame: the game's own corner/edge tiles, scaled by
// whole pixels (never a fraction), with the dark navy interior.
static void draw_box_px(RectFS r, int px) {
  int t = 8 * px;
  int left = (int)r.x, top = (int)r.y;
  int right = (int)(r.x + r.w), bottom = (int)(r.y + r.h);
  int inner_w = right - left - 2 * t, inner_h = bottom - top - 2 * t;
  if (!tex_box || inner_w <= 0 || inner_h <= 0) {
    fill_rect(r.x, r.y, r.w, r.h, COL_BOX);
    draw_frame(r.x, r.y, r.w, r.h, 2, COL_BOX_BORDER);
    return;
  }
  int inner_x = left + t, inner_y = top + t;
  int right_edge = right - t, bottom_edge = bottom - t;
  SDL_Rect interior = {inner_x, inner_y, inner_w, inner_h};
  set_color(COL_BOX);
  SDL_RenderFillRect(ss_r, &interior);
  SDL_Rect s[8] = {
    {0, 0, 8, 8}, {8, 0, 8, 8}, {16, 0, 8, 8},   // top row
    {0, 8, 8, 8}, {16, 8, 8, 8},                 // left/right
    {0, 16, 8, 8}, {8, 16, 8, 8}, {16, 16, 8, 8} // bottom row
  };
  SDL_Rect d[8] = {
    {left, top, t, t}, {inner_x, top, inner_w, t}, {right_edge, top, t, t},
    {left, inner_y, t, inner_h}, {right_edge, inner_y, t, inner_h},
    {left, bottom_edge, t, t}, {inner_x, bottom_edge, inner_w, t},
    {right_edge, bottom_edge, t, t}
  };
  for (int i = 0; i < 8; i++) SDL_RenderCopy(ss_r, tex_box, &s[i], &d[i]);
}
static void menu_box(RectFS r, uint32_t border) {
  (void)border;
  draw_box_px(r, ss);
}

// textures from second_screen.c buffers
static SDL_Texture *make_tex(int w, int h, const uint32_t *px, bool blend) {
  SDL_Texture *t = SDL_CreateTexture(ss_r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, w, h);
  if (!t) return NULL;
  SDL_UpdateTexture(t, NULL, px, w * 4);
  if (blend) SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
  return t;
}

// Tile a theme texture across r at 2x, clipped
static void draw_tiled(SDL_Texture *tex, int tw, int th, RectFS r, uint32_t fallback) {
  if (!tex) { fill_rect(r.x, r.y, r.w, r.h, fallback); return; }
  SDL_Rect clip = {(int)r.x, (int)r.y, (int)r.w, (int)r.h};
  SDL_RenderSetClipRect(ss_r, &clip);
  float sw = tw * 2.0f, sh = th * 2.0f;
  for (float y = r.y; y < r.y + r.h; y += sh)
    for (float x = r.x; x < r.x + r.w; x += sw) {
      SDL_FRect dst = {x, y, sw, sh};
      SDL_RenderCopyF(ss_r, tex, NULL, &dst);
    }
  SDL_RenderSetClipRect(ss_r, NULL);
}

static bool try_load_art(void) {
  static uint32_t buf[512 * 512];   // reused for every sheet; world map is the largest
  uint8_t lay[16 * 25];

  // Flat SNES menu field; the old procedural checker is gone for good.
  if (!tex_bg_menu) {
    static uint32_t flat[8 * 8];
    for (int i = 0; i < 64; i++) flat[i] = COL_BG_MENU;
    tex_bg_menu = make_tex(8, 8, flat, false);
  }
  if (!tex_bg_parch) tex_bg_parch = make_tex(kSSTexParch_W, kSSTexParch_H, kSSTexParch, false);
  if (!tex_bg_stone) tex_bg_stone = make_tex(kSSTexStone_W, kSSTexStone_H, kSSTexStone, false);

  // cheap probe: the engine hasn't parsed zelda3_assets.dat yet
  if (SS_GetDungeonLayout(0, lay, sizeof(lay)) < 0) return false;
  if (!SS_RenderWorldMap(buf, false)) return false;
  tex_map[0] = make_tex(512, 512, buf, false);
  SS_RenderWorldMap(buf, true);
  tex_map[1] = make_tex(512, 512, buf, false);

  SS_RenderIconSheet(buf);
  tex_icons = make_tex(SS_ICON_COLS * 16, ((kIconCount + kIconCols - 1) / kIconCols) * 16, buf, true);
  SS_RenderGlyphSheet(buf);
  tex_glyphs = make_tex(SS_GLYPH_COLS * 8, ((kGlyphCount + kGlyphCols - 1) / kGlyphCols) * 8, buf, true);
  SS_RenderLetterSheet(buf);
  tex_letters = make_tex(16 * 8, 2 * 8, buf, true);

  SS_RenderHudBoxSheet(buf);
  // Match the bottom border's inner padding to the panel fill. The outer
  // black outline and the gold and white details stay in the frame texture.
  for (int y = 16; y < 20; y++)
    for (int x = 4; x < 20; x++)
      if (buf[y * 24 + x] == COL(0, 0, 0)) buf[y * 24 + x] = COL_BOX;
  tex_box = make_tex(24, 24, buf, true);
  // Dynamic panels are uploaded on demand; create the textures up front.
  tex_pend = SDL_CreateTexture(ss_r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, 80, 72);
  tex_cryst = SDL_CreateTexture(ss_r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, 80, 72);
  tex_heartpiece = SDL_CreateTexture(ss_r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, 16, 16);
  SDL_SetTextureBlendMode(tex_pend, SDL_BLENDMODE_BLEND);
  SDL_SetTextureBlendMode(tex_cryst, SDL_BLENDMODE_BLEND);
  SDL_SetTextureBlendMode(tex_heartpiece, SDL_BLENDMODE_BLEND);

  SS_RenderLinkFace(buf, 0);
  tex_face = make_tex(16, 16, buf, true);

  tex_floor = SDL_CreateTexture(ss_r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, 80, 80);
  SDL_SetTextureBlendMode(tex_floor, SDL_BLENDMODE_BLEND);
  tex_mapicons = SDL_CreateTexture(ss_r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, 32, 8);
  SDL_SetTextureBlendMode(tex_mapicons, SDL_BLENDMODE_BLEND);

  for (int i = 0; i < 14; i++) {
    int r = SS_GetDungeonLayout(i, lay, sizeof(lay));
    if (r < 0) return false;
    Dungeon *d = &dungeons[i];
    d->name = kDungeonNames[i];
    d->boss = kDungeonBoss[i];
    d->floors = r & 0xFF;
    if (d->floors > 16) d->floors = 16;
    d->basements = (r >> 8) & 0xFF;
    for (int f = 0; f < d->floors; f++)
      memcpy(d->layout[f], lay + f * 25, 25);
  }
  return true;
}

// panels

static void draw_cinema(void) {
  fill_rect(0, 0, W, H, COL_BOX & 0xff000000u);  // black
  draw_frame(12 * u, 12 * u, W - 24 * u, H - 24 * u, 2 * u, COL_GOLD_DARK);
  float t = SDL_GetTicks() / 1000.0f;
  float pulse = sinf(t * 1.5f) * 0.5f + 0.5f;
  uint8_t g = (uint8_t)(150 + 100 * pulse);
  uint32_t c = COL(g, (uint8_t)(g * 0.83f), (uint8_t)(g * 0.41f));
  float s = (W < H ? W : H) * 0.06f;
  float cx = W / 2.0f, cy = H / 2.0f;
  tri_up(cx, cy - s, s, c);            // top
  tri_up(cx - s * 0.58f, cy, s, c);    // bottom-left
  tri_up(cx + s * 0.58f, cy, s, c);    // bottom-right
}

static void draw_overworld(RectFS r, int link_x, int link_y, int area) {
  plaque_count = 0;
  // parchment sheet with gold frame
  draw_tiled(tex_bg_parch, kSSTexParch_W, kSSTexParch_H, r, COL_BG_PARCH);
  draw_frame(r.x + u, r.y + u, r.w - 2 * u, r.h - 2 * u, 3 * u, COL_GOLD_DARK);
  draw_frame(r.x + 4 * u, r.y + 4 * u, r.w - 8 * u, r.h - 8 * u, 2 * u, COL_GOLD);

  float pad = 16 * u;
  RectFS m = {r.x + pad, r.y + pad, r.w - 2 * pad, r.h - 2 * pad};

  bool dark = (area & 0x40) != 0;
  SDL_Texture *map = tex_map[dark ? 1 : 0];
  float px = 128.0f + (link_x / 4096.0f) * 256.0f;
  float py = 128.0f + (link_y / 4096.0f) * 256.0f;

  SDL_Rect clip = {(int)m.x, (int)m.y, (int)m.w, (int)m.h};
  SDL_RenderSetClipRect(ss_r, &clip);

  float scale, ox, oy;
  if (whole_map) {
    scale = (m.w < m.h ? m.w : m.h) / 512.0f;
    ox = m.x + m.w / 2 - 256.0f * scale;
    oy = m.y + m.h / 2 - 256.0f * scale;
  } else {
    scale = 2.6f * u;
    float cxm = clampf(px, m.w / scale / 2, 512.0f - m.w / scale / 2);
    float cym = clampf(py, m.h / scale / 2, 512.0f - m.h / scale / 2);
    ox = m.x + m.w / 2 - cxm * scale;
    oy = m.y + m.h / 2 - cym * scale;
  }
  SDL_FRect dst = {ox, oy, 512 * scale, 512 * scale};
  SDL_RenderCopyF(ss_r, map, NULL, &dst);

  // X marks for unclaimed pendants / crystals
  const int (*marks)[3] = dark ? kCrystalMarks : kPendantMarks;
  int nmarks = dark ? 7 : 3;
  int owned = sram8(dark ? 0x7A : 0x74);
  for (int i = 0; i < nmarks; i++) {
    if (owned & marks[i][0]) continue;
    float mx = ox + (128.0f + marks[i][1] / 4096.0f * 256.0f) * scale;
    float my = oy + (128.0f + marks[i][2] / 4096.0f * 256.0f) * scale;
    float d = 3 * u;
    fill_rect(mx - d, my - 2 * d, 2 * d, d, COL_GOLD);
    fill_rect(mx - 2 * d, my - d, 4 * d, d, COL_GOLD);
    fill_rect(mx - 2 * d, my, 4 * d, d, COL_GOLD);
    fill_rect(mx - d, my + d, 2 * d, d, COL_GOLD);
  }

  // Link's bobbing head
  float fx = ox + px * scale, fy = oy + py * scale;
  float bob = sinf(SDL_GetTicks() / 300.0f) * 2 * u;
  float fs = (float)ss * (whole_map ? 1 : 2);   // face tex is 16px (Java pre-scaled to 32)
  SDL_FRect fdst = {fx - 16 * fs / 2, fy - 16 * fs / 2 + bob, 16 * fs, 16 * fs};
  SDL_RenderCopyF(ss_r, tex_face, NULL, &fdst);
  SDL_RenderSetClipRect(ss_r, NULL);

  // zoom toggle button
  float bs2 = 52 * u, bx = r.x + 18 * u, by = r.y + 18 * u;
  zoom_r = (RectFS){bx, by, bs2, bs2};
  fill_rect(bx, by, bs2, bs2, COL_BOX);
  draw_frame(bx, by, bs2, bs2, 2 * u, COL_GOLD);
  draw_frame(bx + 3 * u, by + 3 * u, bs2 - 6 * u, bs2 - 6 * u, u, COL_STONE_EDGE_D);
  float cxb = bx + bs2 / 2, cyb = by + bs2 / 2, arm = 14 * u, th = 5 * u;
  fill_rect(cxb - arm, cyb - th / 2, arm * 2, th, COL(255, 255, 255));
  if (whole_map) fill_rect(cxb - th / 2, cyb - arm, th, arm * 2, COL(255, 255, 255));
}

static void draw_dungeon(RectFS r, int link_x, int link_y, int room, int dungeon_info) {
  plaque_count = 0;
  zoom_r = (RectFS){0};
  int palace = dungeon_info & 0xFF;
  int floor = (int8_t)(dungeon_info >> 8);
  Dungeon *d = (palace >= 0 && palace < 14) ? &dungeons[palace] : NULL;

  float bs = (float)ss;
  const char *name = d ? d->name : "DUNGEON";
  float tw = text_width(name, bs);
  float bx = r.x + r.w / 2 - tw / 2, by = r.y + 20 * u;
  fill_round(bx - 20 * u, by - 9 * u, tw + 40 * u, 8 * bs + 18 * u, 8 * u, COL_STONE_EDGE_L);
  fill_round(bx - 18 * u, by - 7 * u, tw + 36 * u, 8 * bs + 14 * u, 7 * u, COL_STONE_INSET);
  draw_text(name, bx, by, bs);
  if (!d) return;

  if (view_floor_touched_at && SDL_GetTicks() - view_floor_touched_at > 6000) {
    view_floor_offset = 0;
    view_floor_touched_at = 0;
  }
  int li = floor + view_floor_offset + d->basements;
  if (li < 0) li = 0;
  if (li > d->floors - 1) li = d->floors - 1;
  int view_floor = li - d->basements;

  // floor plaques down the left side
  float ph = 50 * u, pw = 100 * u, pgap = 8 * u;
  float px0 = r.x + 24 * u, py0 = r.y + 78 * u;
  for (int f = d->floors - 1; f >= 0; f--) {
    int fl = f - d->basements;
    if (plaque_count >= 16) break;
    RectFS *pr = &plaque_r[plaque_count];
    *pr = (RectFS){px0, py0, pw, ph};
    plaque_floor[plaque_count] = fl;
    plaque_count++;
    bool sel = (fl == view_floor);
    fill_round(pr->x, pr->y, pr->w, pr->h, 6 * u, sel ? COL(160, 200, 255) : COL_STONE_EDGE_L);
    fill_round(pr->x + 2 * u, pr->y + 2 * u, pr->w - 4 * u, pr->h - 4 * u, 5 * u,
               sel ? COL_PLAQUE_SEL : COL_PLAQUE);
    char label[16];
    if (fl >= 0) snprintf(label, sizeof(label), "%dF", fl + 1);
    else snprintf(label, sizeof(label), "B%d", -fl);
    float tx = pr->x + pr->w / 2 - text_width(label, (float)ss) / 2 + (fl == floor ? 14 * u : 0);
    draw_text(label, tx, pr->y + pr->h / 2 - 4 * (float)ss, (float)ss);
    if (fl == floor) {
      float fsz = (float)(16 * (ss >= 3 ? 2 : 1));
      SDL_FRect fdst = {pr->x + 4 * u, pr->y + pr->h / 2 - fsz / 2, fsz, fsz};
      SDL_RenderCopyF(ss_r, tex_face, NULL, &fdst);
    }
    py0 += ph + pgap;
  }

  // the floor map square
  float inset = 20 * u;
  float mx0 = px0 + pw + 28 * u, my0 = r.y + 74 * u;
  float avail_w = r.x + r.w - inset - mx0, avail_h = r.y + r.h - inset - my0;
  float msize = avail_w < avail_h ? avail_w : avail_h;
  mx0 += (avail_w - msize) / 2;
  my0 += (avail_h - msize) / 2;
  fill_round(mx0, my0, msize, msize, 10 * u, COL_STONE_EDGE_D);
  fill_round(mx0 + 3 * u, my0 + 3 * u, msize - 6 * u, msize - 6 * u, 8 * u, COL_STONE_INSET);

  const uint8_t *lay = d->layout[li];
  float cell = (msize - 24 * u) / 5.0f;
  float gx = mx0 + 12 * u, gy = my0 + 12 * u;

  // the floor's rooms with the game's own map tiles
  static uint32_t floor_buf[80 * 80];
  if (!SS_RenderDungeonFloor(palace, li, floor_buf)) return;
  SDL_UpdateTexture(tex_floor, NULL, floor_buf, 80 * 4);
  SDL_FRect fdst = {gx, gy, 5 * cell, 5 * cell};
  SDL_RenderCopyF(ss_r, tex_floor, NULL, &fdst);

  // overlay sprites: blinking here-dot + boss skull
  static uint32_t icon_buf[32 * 8];
  bool icons = SS_RenderMapIcons(palace, icon_buf);
  if (icons) SDL_UpdateTexture(tex_mapicons, NULL, icon_buf, 32 * 4);
  bool has_compass = (sram16(0x64) & (0x8000 >> palace)) != 0;
  uint32_t frame = SDL_GetTicks() / 17;
  float ms = cell / 16.0f;

  for (int i = 0; i < 25; i++) {
    int v = lay[i];
    if (v == 0x0F) continue;
    int col = i % 5, row = i / 5;
    float x = gx + col * cell, y = gy + row * cell;
    bool is_cur = (v == (room & 0xFF)) && view_floor == floor;

    if (icons && has_compass && palace >= 2 && v == d->boss &&
        (dung_flag(v) & 0x800) == 0 && (frame & 0xF) < 10) {
      int pos = kDungeonBossPos[palace];
      if (pos >= 0) {
        float sx = x + (pos >> 8) * ms, sy = y + (pos & 0xFF) * ms;
        SDL_Rect src = {24, 0, 8, 8};
        SDL_FRect dd = {sx, sy, 8 * ms, 8 * ms};
        SDL_RenderCopyF(ss_r, tex_mapicons, &src, &dd);
      }
    }
    if (is_cur) {
      draw_frame(x + 1.5f * u, y + 1.5f * u, cell - 3 * u, cell - 3 * u, 3 * u, COL_GOLD);
      if (icons) {
        int p = kDotPalette[(frame >> 2) & 3];
        float sx = x + (((link_x & 0x1E0) >> 5) - 3) * ms;
        float sy = y + (((link_y & 0x1E0) >> 5) - 3) * ms;
        SDL_Rect src = {p * 8, 0, 8, 8};
        SDL_FRect dd = {sx, sy, 8 * ms, 8 * ms};
        SDL_RenderCopyF(ss_r, tex_mapicons, &src, &dd);
      }
    }
  }
}

static void draw_slot_frame(float x, float y, float size, bool active) {
  fill_rect(x, y, size, size, COL(10, 14, 46));
  draw_frame(x, y, size, size, 2 * u, active ? COL_GOLD : COL(38, 56, 120));
  draw_frame(x + 2 * u, y + 2 * u, size - 4 * u, size - 4 * u, u, COL(20, 30, 78));
}

static void draw_items(RectFS r) {
  menu_box(r, COL_BOX_BORDER);
  draw_text("ITEMS", r.x + r.w / 2 - text_width("ITEMS", 2 * (float)ss) / 2,
            r.y + 30 * u, 2 * (float)ss);

  // SNES inventory geometry: 3-tile cells (24 px source) scaled by ss.
  float cellW = 24.0f * (float)ss;
  grid_cell = cellW;
  grid_x = r.x + r.w / 2 - cellW * 2.5f;
  grid_y = r.y + r.h / 2 - cellW * 2.0f - 18 * u;

  int equipped = SS_GetEquippedSlot();
  for (int i = 0; i < 20; i++) {
    int col = i % 5, row = i / 5;
    float x = grid_x + col * cellW, y = grid_y + row * cellW;
    draw_slot_frame(x + 3 * u, y + 3 * u, cellW - 6 * u, i + 1 == equipped);
    int lv = (i == 15) ? bottle_level() : sram8(0x40 + i);
    if (lv > kSS_ItemMaxLevel[i]) lv = kSS_ItemMaxLevel[i];
    if (lv > 0) {
      float is = (float)ss;
      draw_icon(kSS_ItemCell[i][lv], x + (cellW - 16 * is) / 2, y + (cellW - 16 * is) / 2, is);
      if (i == 3) {            // bombs
        draw_number(sram8(0x43), 2, x + cellW - 2 * 8 * ss - 3 * u,
                    y + cellW - 8 * ss - 3 * u, (float)ss, false);
      } else if (i == 0) {     // bow / arrows
        draw_number(sram8(0x77), 2, x + cellW - 2 * 8 * ss - 3 * u,
                    y + cellW - 8 * ss - 3 * u, (float)ss, false);
      }
    }
    if (i == tap_flash_slot && SDL_GetTicks() < tap_flash_until)
      draw_frame(x + 5 * u, y + 5 * u, cellW - 10 * u, cellW - 10 * u, 2 * u, COL_BOX_BORDER2);
  }

  // The original menu names the equipped item; keep that SNES touch.
  if (equipped >= 1 && equipped <= 20) {
    const char *name = kItemNames[equipped - 1];
    char up[24]; int n = 0;
    for (; name[n] && n < 23; n++) up[n] = (name[n] >= 'a' && name[n] <= 'z') ? name[n] - 32 : name[n];
    up[n] = 0;
    float bw = text_width(up, (float)ss) + 48 * u;
    float bx = r.x + r.w / 2 - bw / 2, by = grid_y + 4 * cellW + 40 * u;
    fill_rect(bx, by, bw, 52 * u, COL(10, 14, 46));
    draw_frame(bx, by, bw, 52 * u, 2 * u, COL(38, 56, 120));
    draw_text(up, bx + 24 * u, by + 14 * u, (float)ss);
  }
}

static void draw_progress_panel(SDL_Texture *tex, RectFS r, bool crystals, uint8_t flags) {
  if (!tex) return;
  if (!SS_RenderProgressPanel(panel_buf, crystals, flags)) return;
  SDL_UpdateTexture(tex, NULL, panel_buf, 80 * 4);
  SDL_FRect d = {r.x, r.y, r.w, r.h};
  SDL_RenderCopyF(ss_r, tex, NULL, &d);
}

static void draw_gear(RectFS r) {
  menu_box(r, COL_BOX_BORDER2);
  float g = (float)ss;
  draw_text("GEAR", r.x + r.w / 2 - text_width("GEAR", 2 * g) / 2, r.y + 30 * u, 2 * g);

  // The progress panels are the exact SNES 10x9 tile blocks, frame included.
  float pw = 80 * g, ph = 72 * g;
  float pxx = r.x + r.w - pw - 34 * u;
  float py0 = r.y + 72 * u;
  float left_w = pxx - (r.x + 40 * u) - 22 * u;

  int sword = sram8(0x59), shield = sram8(0x5A);
  int gear_cells[7];
  gear_cells[0] = (sword > 0 && sword != 0xFF) ? SS_ICON_SWORD_1 + (sword > 4 ? 3 : sword - 1) : -1;
  gear_cells[1] = (shield > 0 && shield != 0xFF) ? SS_ICON_SHIELD_1 + (shield > 3 ? 2 : shield - 1) : -1;
  gear_cells[2] = SS_ICON_ARMOR_0 + (sram8(0x5B) > 2 ? 2 : sram8(0x5B));
  gear_cells[3] = sram8(0x54) > 0 ? SS_ICON_GLOVES_1 + (sram8(0x54) > 2 ? 1 : sram8(0x54) - 1) : -1;
  gear_cells[4] = sram8(0x55) > 0 ? SS_ICON_BOOTS_1 : -1;
  gear_cells[5] = sram8(0x56) > 0 ? SS_ICON_FLIPPERS_1 : -1;
  gear_cells[6] = sram8(0x57) > 0 ? SS_ICON_MOONPEARL_1 : -1;

  float isz = 16 * g;
  float step = left_w / 7.0f;
  float ex0 = r.x + 40 * u;
  float ey = r.y + 152 * u;
  draw_text("EQUIPMENT", ex0, ey - 32 * u, g);
  for (int i = 0; i < 7; i++) {
    float x = ex0 + i * step + (step - isz) / 2;
    draw_slot_frame(x - 6 * u, ey - 6 * u, isz + 12 * u, false);
    if (gear_cells[i] >= 0) draw_icon(gear_cells[i], x, ey, g);
  }

  // Bottles use the game's own bottle sprites, no invented slots.
  float by = r.y + 322 * u;
  draw_text("BOTTLES", ex0, by - 32 * u, g);
  float bstep = left_w / 4.0f;
  if (bstep > 32 * g) bstep = 32 * g;
  for (int i = 0; i < 4; i++) {
    int lv = sram8(0x5C + i);
    if (lv > 7) lv = 7;
    float x = ex0 + i * bstep + (bstep - isz) / 2;
    draw_slot_frame(x - 6 * u, by - 6 * u, isz + 12 * u, false);
    if (lv > 0) draw_icon(SS_ICON_BOTTLE_1 + (lv - 1), x, by, g);
  }

  // Counters keep the original glyphs and the max-ammo yellow digits.
  static const int kBombCap[8]  = {10, 15, 20, 25, 30, 35, 40, 50};
  static const int kArrowCap[8] = {30, 35, 40, 45, 50, 55, 60, 70};
  bool bombs_max = sram8(0x43) >= kBombCap[sram8(0x70) & 7];
  bool arrows_max = sram8(0x77) >= kArrowCap[sram8(0x71) & 7];
  float cy = r.y + 450 * u;
  float cg = g;
  draw_glyph(SS_GLYPH_BOMB0, ex0, cy, cg);
  draw_glyph(SS_GLYPH_BOMB1, ex0 + 8 * cg, cy, cg);
  draw_number(sram8(0x43), 2, ex0 + 20 * cg, cy, cg, bombs_max);
  draw_glyph(SS_GLYPH_ARROW0, ex0 + 70 * cg, cy, cg);
  draw_glyph(SS_GLYPH_ARROW1, ex0 + 78 * cg, cy, cg);
  draw_number(sram8(0x77), 2, ex0 + 90 * cg, cy, cg, arrows_max);
  draw_glyph(SS_GLYPH_RUPEE, ex0, cy + 34 * u, cg);
  int rupees = sram16(0x62); if (rupees > 9999) rupees = 9999;
  draw_number(rupees, 4, ex0 + 14 * cg, cy + 34 * u, cg, false);

  // Heart pieces: four quarters of the original heart container.
  int pieces = sram8(0x6B) & 3;
  if (tex_heartpiece) {
    uint32_t hb[16 * 16];
    if (SS_RenderHeartPiece(hb, pieces)) {
      SDL_UpdateTexture(tex_heartpiece, NULL, hb, 16 * 4);
      SDL_FRect hd = {ex0, cy + 76 * u, 16 * g, 16 * g};
      SDL_RenderCopyF(ss_r, tex_heartpiece, NULL, &hd);
    }
  }
  draw_text("PIECES", ex0 + 22 * g, cy + 80 * u, g);

  // link_which_pendants (0x7EF374): bit0 Courage, bit1 Wisdom, bit2 Power
  uint8_t pf = 0;
  if (sram8(0x74) & 1) pf |= 1;   // Courage
  if (sram8(0x74) & 2) pf |= 2;   // Wisdom
  if (sram8(0x74) & 4) pf |= 4;   // Power
  draw_progress_panel(tex_pend, (RectFS){pxx, py0, pw, ph}, false, pf);

  float cy0 = py0 + ph + 60 * u;
  draw_progress_panel(tex_cryst, (RectFS){pxx, cy0, pw, ph}, true, sram8(0x7A) & 0x7F);
}

// SNES HUD column: the game's own counters, magic meter, Y slot and hearts.
static void draw_sidebar(float x, float y, float w, float h, bool dungeon_mode) {
  menu_box((RectFS){x, y, w, h}, COL_BOX_BORDER);
  float g = (float)ss;
  float pad = 8 * ss + 8 * u;
  float ix = x + pad, ne = x + w - pad;
  float ry = y + pad;

  // rupee / bombs / arrows / keys, in the original glyphs
  draw_glyph(SS_GLYPH_RUPEE, ix, ry, g);
  int rupees = sram16(0x62); if (rupees > 9999) rupees = 9999;
  draw_number(rupees, 4, ne - 4 * 8 * g - 6 * u, ry, g, false);
  ry += 9 * g;
  static const int kBombCap[8]  = {10, 15, 20, 25, 30, 35, 40, 50};
  static const int kArrowCap[8] = {30, 35, 40, 45, 50, 55, 60, 70};
  bool bombs_max = sram8(0x43) >= kBombCap[sram8(0x70) & 7];
  bool arrows_max = sram8(0x77) >= kArrowCap[sram8(0x71) & 7];
  draw_glyph(SS_GLYPH_BOMB0, ix, ry, g); draw_glyph(SS_GLYPH_BOMB1, ix + 8 * g, ry, g);
  draw_number(sram8(0x43), 2, ne - 2 * 8 * g - 6 * u, ry, g, bombs_max);
  ry += 9 * g;
  draw_glyph(SS_GLYPH_ARROW0, ix, ry, g); draw_glyph(SS_GLYPH_ARROW1, ix + 8 * g, ry, g);
  draw_number(sram8(0x77), 2, ne - 2 * 8 * g - 6 * u, ry, g, arrows_max);
  if (dungeon_mode && sram8(0x6F) != 0xFF) {
    ry += 9 * g;
    draw_glyph(SS_GLYPH_KEY, ix, ry, g);
    draw_number(sram8(0x6F), 1, ne - 8 * g, ry, g, false);
  }
  // Leave a gap after the full 8-pixel glyph cell, including the key row.
  float counters_bottom = ry + 8 * g;
  fill_rect(ix, counters_bottom + 8 * u, ne - ix, 2 * u, COL_STONE_EDGE_D);

  float mid = y + h * 0.38f;

  // square Y slot with the equipped item
  float slot = 20 * g;                        // 60 px at 1024x768
  RectFS ys = {ix, mid, slot, slot};
  y_ring_r = ys;
  int slot_i = SS_GetEquippedSlot();
  draw_text("Y", ys.x, mid - 30 * u, g);
  draw_slot_frame(ys.x, ys.y, ys.w, slot_i >= 1 && slot_i <= 20);
  if (slot_i >= 1 && slot_i <= 20) {
    int i = slot_i - 1;
    int lv = (i == 15) ? bottle_level() : sram8(0x40 + i);
    if (lv < 0) lv = 0;
    if (lv > kSS_ItemMaxLevel[i]) lv = kSS_ItemMaxLevel[i];
    if (lv > 0) draw_icon(kSS_ItemCell[i][lv], ys.x + 6 * u, ys.y + 6 * u, g);
  } else {
    draw_text("Y", ys.x + slot / 2 - 4 * g, ys.y + slot / 2 - 4 * g, g);
  }

  // Vertical magic meter, drawn like the SNES one: white capsule, black
  // interior, green charge rising from the bottom. The tilemap indices for
  // this meter live in the background set, which the atlas does not carry.
  {
    int magic = sram8(0x6E); if (magic > 128) magic = 128;
    float mw = 12 * g, mh = 48 * g;
    float mx = x + w - pad - mw - 6 * u, my = mid - 12 * u;
    // 2-step chamfered SNES capsule: g-thick white outline, black well, left highlight
    fill_rect(mx + 2 * g, my, mw - 4 * g, mh, COL(248, 248, 248));
    fill_rect(mx + g, my + g, mw - 2 * g, mh - 2 * g, COL(248, 248, 248));
    fill_rect(mx, my + 2 * g, mw, mh - 4 * g, COL(248, 248, 248));
    fill_rect(mx + 2 * g, my + g, mw - 4 * g, mh - 2 * g, COL(6, 8, 22));
    fill_rect(mx + g, my + 2 * g, mw - 2 * g, mh - 4 * g, COL(6, 8, 22));
    float ih = mh - 4 * g;
    float fh = ih * (float)magic / 128.0f;
    if (fh > 0) {
      fill_rect(mx + g, my + 2 * g + ih - fh, mw - 2 * g, fh, COL(46, 176, 66));
      fill_rect(mx + g, my + 2 * g + ih - fh, g, fh, COL(120, 232, 120));
    }
    if (sram8(0x7B) >= 1) {
      float hx = mx + mw / 2 - 12 * g;
      if (hx + 24 * g > ne - 4 * u) hx = ne - 4 * u - 24 * g;
      float hy0 = my - 8 * g - 2 * u;
      draw_glyph(SS_GLYPH_HALF0, hx, hy0, g);
      draw_glyph(SS_GLYPH_HALF1, hx + 8 * g, hy0, g);
      draw_glyph(SS_GLYPH_HALF2, hx + 16 * g, hy0, g);
    }
    float mlx = mx + mw / 2 - text_width("MAGIC", g) / 2;
    float mlmax = ne - 4 * u - text_width("MAGIC", g);
    if (mlx > mlmax) mlx = mlmax;
    if (mlx < ix) mlx = ix;
    draw_text("MAGIC", mlx, my + mh + 10 * u, g);
  }

  // hearts: five per row, up to 20, using the game's full/half/empty sprites
  int cap = sram8(0x6C) >> 3; if (cap > 20) cap = 20;
  int cur = sram8(0x6D);
  int rows = (cap + 4) / 5; if (rows < 1) rows = 1;
  float hw = 8 * g;                       // a HUD heart cell is 8x8 source px
  float hx0 = x + (w - 5 * hw) / 2;
  float hy = y + h - pad - rows * hw;
  if (cap > 0) {
    fill_rect(ix, hy - 44 * u, ne - ix, 2 * u, COL_STONE_EDGE_D);
    draw_text("LIFE", x + (w - text_width("LIFE", g)) / 2, hy - 28 * u, g);
  }
  for (int i = 0; i < cap; i++) {
    int glyph = i < (cur >> 3) ? SS_GLYPH_HEART_FULL
              : (i == (cur >> 3) && (cur & 7) >= 4 ? SS_GLYPH_HEART_HALF : SS_GLYPH_HEART_EMPTY);
    draw_glyph(glyph, hx0 + (i % 5) * hw, hy + (i / 5) * hw, g);
  }
}

static void remap_button(int row, int button) {
  if (pad_controls[row] == button)
    return;

  int controls[kGamepadBindingCount];
  memcpy(controls, pad_controls, sizeof(controls));
  for (int i = 0; i < kGamepadBindingCount; i++) {
    if (controls[i] == button) {
      controls[i] = controls[row];
      break;
    }
  }
  controls[row] = button;
  unsigned updates = 0;
  if (memcmp(controls, pad_controls, kGamepadControlCount * sizeof(controls[0])) != 0)
    updates |= kGamepadUpdateControls;
  if (controls[kGamepadBindingTurbo] != pad_controls[kGamepadBindingTurbo])
    updates |= kGamepadUpdateTurbo;
  if (WriteGamepadBindings(controls, updates)) {
    memcpy(pad_controls, controls, sizeof(pad_controls));
    SS_SetGamepadBindings(pad_controls, updates);
  } else {
    settings_save_error_at = SDL_GetTicks();
  }
}

static bool save_hud_preference(bool hide) {
  if (!hide)
    return remove(".ss_hidehud") == 0 || errno == ENOENT;
  FILE *file = fopen(".ss_hidehud", "wb");
  return file && fclose(file) == 0;
}

static void leave_remap(void) {
  if (remap_arm >= 0) SS_ArmButtonCapture(false);
  remap_arm = -1;
  remap_mode = false;
}

static void draw_cog(float cx, float cy, float r) {
  for (int i = 0; i < 8; i++) {
    float a = (float)M_PI / 4 * i;
    fill_circle(cx + cosf(a) * r, cy + sinf(a) * r, r * 0.3f, COL(255, 255, 255));
  }
  fill_circle(cx, cy, r * 0.85f, COL(255, 255, 255));
  fill_circle(cx, cy, r * 0.38f, COL_BOX);
}

static void draw_settings_row(RectFS *row, bool armed) {
  fill_rect(row->x, row->y, row->w, row->h, COL_BOX);
  draw_frame(row->x, row->y, row->w, row->h, 2 * u,
             armed ? COL_GOLD : COL_STONE_EDGE_L);
}

static void draw_remap_panel(RectFS r) {
  draw_text("REMAP", r.x + r.w / 2 - text_width("REMAP", 2 * (float)ss) / 2,
            r.y + 26 * u, 2 * (float)ss);
  float bw = text_width("BACK", (float)ss) + 28 * u;
  remap_back_r = (RectFS){r.x + r.w - 24 * u - bw, r.y + 26 * u, bw, 44 * u};
  draw_settings_row(&remap_back_r, false);
  draw_text("BACK", remap_back_r.x + remap_back_r.w / 2 - text_width("BACK", (float)ss) / 2,
            remap_back_r.y + remap_back_r.h / 2 - 4 * (float)ss, (float)ss);

  // resolve a pending capture from the game thread
  if (remap_arm >= 0) {
    int b = SS_GetCapturedButton();
    if (b >= 0) {
      remap_button(remap_arm, b);
      remap_arm = -1;
    } else if (b == -1 || SDL_GetTicks() - remap_arm_at > 8000) {
      SS_ArmButtonCapture(false);
      remap_arm = -1;
    }
  }

  float row_h = 58 * u, gap = 12 * u;
  float col_w = (r.w - 3 * 24 * u) / 2;
  float y0 = r.y + 100 * u;
  const int rows_per_column = kGamepadControlCount / 2;
  for (int i = 0; i < kGamepadBindingCount; i++) {
    int col = i == kGamepadBindingTurbo ? 0 : i / rows_per_column;
    int row_i = i == kGamepadBindingTurbo ? rows_per_column : i % rows_per_column;
    float x = r.x + 24 * u + col * (col_w + 24 * u);
    float y = y0 + row_i * (row_h + gap);
    RectFS *row = &remap_row_r[i];
    *row = (RectFS){x, y, col_w, row_h};
    bool armed = remap_arm == i;
    draw_settings_row(row, armed);
    float ty = row->y + row->h / 2 - 4 * (float)ss;
    draw_text(kPadCmdNames[i], row->x + 14 * u, ty, (float)ss);
    int button = pad_controls[i];
    const char *label = armed ? "PRESS"
        : (button >= 0 && button < kGamepadBtn_Count ? kPadButtonLabel[button] : "NONE");
    draw_text(label, row->x + row->w - 14 * u - text_width(label, (float)ss), ty, (float)ss);
  }

  float quit_x = r.x + col_w + 48 * u, quit_y = y0 + rows_per_column * (row_h + gap);
  float ty = quit_y + row_h / 2 - 4 * (float)ss;
  draw_text("QUIT", quit_x + 14 * u, ty, (float)ss);
  const char *quit_buttons = "F + START";
  draw_text(quit_buttons, quit_x + col_w - 14 * u - text_width(quit_buttons, (float)ss), ty, (float)ss);
}

static void draw_settings(RectFS r) {
  menu_box(r, COL_BOX_BORDER);
  if (settings_save_error_at && SDL_GetTicks() - settings_save_error_at < 4000) {
    float y = remap_mode ? r.y + 72 * u : r.y + r.h - 48 * u;
    draw_text("SAVE FAILED", r.x + 28 * u, y, (float)ss);
  }
  if (remap_mode) {
    draw_remap_panel(r);
    return;
  }
  draw_text("SETTINGS", r.x + r.w / 2 - text_width("SETTINGS", 2 * (float)ss) / 2, r.y + 26 * u, 2 * (float)ss);

  bool hud_hidden = SS_IsHudHidden();
  bool crt = SS_IsCrtFilter();
  static const char *const labels[] = {"REMAP BUTTONS", "TOP SCREEN HUD", "CRT FILTER"};
  const char *values[] = {"", hud_hidden ? "OFF" : "ON", crt ? "ON" : "OFF"};
  float row_h = 68 * u, gap = 14 * u;
  float y0 = r.y + 96 * u;
  for (int i = 0; i < SETTINGS_COUNT; i++) {
    RectFS *row = &settings_row_r[i];
    *row = (RectFS){r.x + 28 * u, y0 + i * (row_h + gap), r.w - 56 * u, row_h};
    draw_settings_row(row, false);
    float ty = row->y + row->h / 2 - 4 * (float)ss;
    draw_text(labels[i], row->x + 22 * u, ty, (float)ss);
    if (values[i][0] == 0) {
      // chevron for the remap sub-screen
      float ax = row->x + row->w - 40 * u, ay = row->y + row->h / 2;
      for (float d = 0; d < 14 * u; d += 1.0f) {
        fill_rect(ax - 8 * u + d, ay - 12 * u + d * 0.857f, 5 * u, 2 * u, COL_GOLD);
        fill_rect(ax - 8 * u + d, ay + 12 * u - d * 0.857f - 2 * u, 5 * u, 2 * u, COL_GOLD);
      }
    } else {
      draw_text(values[i], row->x + row->w - 22 * u - text_width(values[i], (float)ss), ty, (float)ss);
    }
  }
}

static void draw_tab_button(RectFS r, const char *label, bool active) {
  fill_rect(r.x, r.y, r.w, r.h, active ? COL(18, 24, 64) : COL_BOX);
  draw_frame(r.x, r.y, r.w, r.h, 2 * u, active ? COL_GOLD : COL(40, 56, 116));
  if (active) fill_rect(r.x + 4 * u, r.y + r.h - 7 * u, r.w - 8 * u, 3 * u, COL_GOLD);
  float s = (float)ss;
  if (label)
    draw_text(label, r.x + r.w / 2 - text_width(label, s) / 2, r.y + r.h / 2 - 4 * s, s);
}

static void draw_tab_bar(float tab_h) {
  float y = H - tab_h + 4 * u;
  float bh = tab_h - 16 * u;
  float sq = bh;   // square settings button on the right
  tab_settings_r = (RectFS){W - 8 * u - sq, y, sq, bh};
  // three equal buttons: GEAR | MAP | ITEMS, left of the settings cog
  float x0 = 8 * u, xr = tab_settings_r.x - 8 * u, tgap = 8 * u;
  float bw = (xr - x0 - 2 * tgap) / 3.0f;
  tab_gear_r  = (RectFS){x0, y, bw, bh};
  tab_map_r   = (RectFS){x0 + bw + tgap, y, bw, bh};
  tab_items_r = (RectFS){x0 + 2 * (bw + tgap), y, bw, bh};
  draw_tab_button(tab_gear_r, "GEAR", tab == TAB_GEAR);
  draw_tab_button(tab_map_r, "MAP", tab == TAB_MAP);
  draw_tab_button(tab_items_r, "ITEMS", tab == TAB_ITEMS);
  draw_tab_button(tab_settings_r, NULL, tab == TAB_SETTINGS);
  draw_cog(tab_settings_r.x + tab_settings_r.w / 2, tab_settings_r.y + tab_settings_r.h / 2,
           bh * 0.24f);
}

// public API

static SDL_Window *main_win;
static bool ss_enabled;

bool SecondScreenSDL_Init(SDL_Window *main_window) {
  const char *env = SDL_getenv("ZELDA3_SECOND_SCREEN");
  if (!env || env[0] != '1') return false;
  main_win = main_window;
  ss_enabled = true;
  return true;
}

// Create the bottom window lazily on the other display, after the game has
// drawn its first frames -- opening a second fullscreen window on the same
// output mid-init can resize the game window under its GL renderer.
static bool ensure_window(void) {
  if (ss_win) return true;

  printf("second screen: creating window...\n");
  fflush(stdout);
  int n = SDL_GetNumVideoDisplays();
  int main_disp = main_win ? SDL_GetWindowDisplayIndex(main_win) : 0;
  if (main_disp < 0) main_disp = 0;
  int target = -1;
  for (int i = 0; i < n; i++)
    if (i != main_disp) { target = i; break; }
  if (target < 0) target = main_disp;
  const char *disp_env = SDL_getenv("ZELDA3_SECOND_SCREEN_DISPLAY");
  if (disp_env && disp_env[0]) {
    target = SDL_atoi(disp_env);
    if (target < 0 || target >= n) target = main_disp;
  }

  const char *title = SDL_getenv("ZELDA3_SECOND_SCREEN_TITLE");
  if (!title || !title[0]) title = "Zelda3 Bottom Screen";
  ss_win = SDL_CreateWindow(title,
                            SDL_WINDOWPOS_CENTERED_DISPLAY(target),
                            SDL_WINDOWPOS_CENTERED_DISPLAY(target), 640, 480,
                            SDL_WINDOW_FULLSCREEN_DESKTOP | SDL_WINDOW_BORDERLESS);
  if (!ss_win) {
    fprintf(stderr, "second screen: CreateWindow failed: %s\n", SDL_GetError());
    ss_enabled = false;
    return false;
  }
  ss_r = SDL_CreateRenderer(ss_win, -1, SDL_RENDERER_SOFTWARE);
  if (!ss_r) {
    fprintf(stderr, "second screen: CreateRenderer failed: %s\n", SDL_GetError());
    SDL_DestroyWindow(ss_win); ss_win = NULL;
    ss_enabled = false;
    return false;
  }
  ss_winid = SDL_GetWindowID(ss_win);
  SDL_GetRendererOutputSize(ss_r, &W, &H);
  if (W <= 0 || H <= 0) { W = 640; H = 480; }
  u = (W < H ? W : H) / 720.0f;
  // Integer sprite scale: 3x at 1024x768, 2x at 640x480.
  ss = (W >= 1024) ? 3 : 2;
  printf("second screen: display %d of %d, %dx%d (u=%.2f)\n", target, n, W, H, u);
  return true;
}

static void handle_tap(float x, float y) {
  int module = SS_GetModule() & 0xFF;
  if (mode_for_module(module) != MODE_GAME || !art_ready) return;

  if (in_rect(&tab_items_r, x, y)) { tab = (tab == TAB_ITEMS) ? TAB_MAP : TAB_ITEMS; leave_remap(); return; }
  if (in_rect(&tab_map_r, x, y))   { tab = TAB_MAP; leave_remap(); return; }
  if (in_rect(&tab_gear_r, x, y))  { tab = (tab == TAB_GEAR) ? TAB_MAP : TAB_GEAR; leave_remap(); return; }
  if (in_rect(&tab_settings_r, x, y)) { tab = (tab == TAB_SETTINGS) ? TAB_MAP : TAB_SETTINGS; leave_remap(); return; }

  if (tab == TAB_SETTINGS) {
    if (remap_mode) {
      if (in_rect(&remap_back_r, x, y)) { leave_remap(); return; }
      for (int i = 0; i < kGamepadBindingCount; i++) {
        if (in_rect(&remap_row_r[i], x, y)) {
          if (remap_arm == i) {
            SS_ArmButtonCapture(false);
            remap_arm = -1;
          } else {
            remap_arm = i;
            remap_arm_at = SDL_GetTicks();
            SS_ArmButtonCapture(true);
          }
          return;
        }
      }
    } else {
      if (in_rect(&settings_row_r[SETTING_REMAP], x, y)) {
        SS_GetGamepadBindings(pad_controls);
        remap_mode = true;
      } else if (in_rect(&settings_row_r[SETTING_HIDE_HUD], x, y)) {
        bool hide = !SS_IsHudHidden();
        if (save_hud_preference(hide))
          SS_SetHudHidden(hide);
        else
          settings_save_error_at = SDL_GetTicks();
      } else if (in_rect(&settings_row_r[SETTING_CRT], x, y)) {
        bool on = !SS_IsCrtFilter();
        if (WriteConfigValue("[Graphics]", "CrtFilter", on ? "1" : "0"))
          SS_SetCrtFilter(on);
        else
          settings_save_error_at = SDL_GetTicks();
      }
    }
    return;
  }

  if (in_rect(&y_ring_r, x, y)) {
    int cur = SS_GetEquippedSlot();
    for (int k = 1; k <= 20; k++) {
      int slot = ((cur - 1 + k) % 20) + 1;
      if (slot_owned(slot - 1)) { SS_EquipSlot(slot); break; }
    }
    return;
  }
  if (tab == TAB_ITEMS && grid_cell > 0) {
    int col = (int)((x - grid_x) / grid_cell);
    int row = (int)((y - grid_y) / grid_cell);
    if (x >= grid_x && y >= grid_y && col >= 0 && col <= 4 && row >= 0 && row <= 3) {
      int i = row * 5 + col;
      if (i < 20 && slot_owned(i)) {
        SS_EquipSlot(i + 1);
        tap_flash_slot = i;
        tap_flash_until = SDL_GetTicks() + 250;
      }
    }
    return;
  }
  if (tab == TAB_MAP) {
    for (int i = 0; i < plaque_count; i++) {
      if (in_rect(&plaque_r[i], x, y)) {
        int floor = (int8_t)(SS_GetDungeon() >> 8);
        view_floor_offset = plaque_floor[i] - floor;
        view_floor_touched_at = SDL_GetTicks();
        return;
      }
    }
    if (in_rect(&zoom_r, x, y)) whole_map = !whole_map;
  }
}

// BananaOS's KMSDRM SDL sends touch events with windowID == 0 (no focused
// desktop window). The lower panel has the only touchscreen, so route those
// events to the second screen. Mouse events keep their window ID.
static bool is_bottom_touch(const SDL_Event *e) {
  return e->tfinger.windowID == ss_winid || e->tfinger.windowID == 0;
}

bool SecondScreenSDL_HandleEvent(const SDL_Event *e) {
  if (!ss_win) return false;
  switch (e->type) {
  case SDL_FINGERDOWN:
    if (is_bottom_touch(e)) { handle_tap(e->tfinger.x * W, e->tfinger.y * H); return true; }
    return false;
  case SDL_FINGERUP: case SDL_FINGERMOTION:
    return is_bottom_touch(e);
  case SDL_MOUSEBUTTONDOWN:
    if (e->button.windowID == ss_winid) {
      if (e->button.which != SDL_TOUCH_MOUSEID)  // real mouse (dev); touch already handled
        handle_tap((float)e->button.x, (float)e->button.y);
      return true;
    }
    return false;
  case SDL_MOUSEBUTTONUP: case SDL_MOUSEMOTION:
    return e->button.windowID == ss_winid;
  case SDL_WINDOWEVENT:
    if (e->window.windowID != ss_winid) return false;
    if (e->window.event == SDL_WINDOWEVENT_SIZE_CHANGED)
      ss_needs_rebuild = true;
    return true;
  default:
    return false;
  }
}

void SecondScreenSDL_Update(void) {
  if (!ss_enabled) return;
  static uint32_t frame_no;
  frame_no++;
  if (!ss_win) {
    if (frame_no < 3) return;      // let the game settle its first GL frames
    if (!ensure_window()) return;  // disables itself on failure
  }
  if (frame_no & 1) return;   // UI renders at 30fps

  // rebuild the renderer if the compositor resized us
  if (ss_needs_rebuild) {
    ss_needs_rebuild = false;
    int w2, h2;
    SDL_GetWindowSize(ss_win, &w2, &h2);
    if ((w2 != W || h2 != H) && w2 > 0 && h2 > 0) {
      rebuild_renderer(w2, h2);
      if (!ss_win || !ss_r) return;
    }
  }

  if (!art_ready) {
    art_ready = try_load_art();
    if (art_ready && !hud_pref_applied) {
      hud_pref_applied = true;
      FILE *f = fopen(".ss_hidehud", "rb");
      if (f) { fclose(f); SS_SetHudHidden(true); }
    }
    if (!art_ready) {
      // engine still booting: quiet dark frame
      set_color(COL_BOX);
      SDL_RenderClear(ss_r);
      SDL_RenderPresent(ss_r);
      return;
    }
  }

  int link_x = SS_GetLinkX(), link_y = SS_GetLinkY();
  int area = SS_GetArea();
  bool indoors = SS_IsIndoors();
  int dungeon_info = SS_GetDungeon();
  int module = SS_GetModule() & 0xFF;
  SS_ReadSram(sram, sizeof(sram));
  SS_ReadDungFlags(dung_flags, sizeof(dung_flags));
  cur_room = area; cur_palace = dungeon_info & 0xFF; cur_floor_now = (int8_t)(dungeon_info >> 8);

  bool dungeon_mode = indoors;
  int ui_mode = mode_for_module(module);
  if (module == 0x12 || module <= 0x05) has_last_outdoor = false;
  // houses/caves have no dungeon map: keep the overworld view frozen at the door.
  // The special overworld screens (>= 0x80: Master Sword glade, Zora's Domain,
  // under the bridge) run in their own small coordinate space near the map origin,
  // which would park the marker in the Lost Woods (#23); freeze it there too.
  // When the live "last outdoor" spot is unknown (fresh save-load, or the view was
  // rebuilt on refocus) recover the doorway from the engine (last tracked outdoor
  // position, else its exit table) so the map still shows instead of getting stuck
  // on the cinema card (#9).
  bool in_house = ui_mode == MODE_GAME && indoors && (dungeon_info & 0xFF) == 0xFF;
  bool special = ui_mode == MODE_GAME && !indoors && area >= 0x80;
  int exit_pos[3];
  bool have_exit = (in_house || special) && !has_last_outdoor && SS_GetIndoorExit(exit_pos);
  if ((in_house || special) && !has_last_outdoor && !have_exit) ui_mode = MODE_CINEMA;
  if (ui_mode != MODE_GAME) {
    draw_cinema();
    SDL_RenderPresent(ss_r);
    return;
  }
  if (!indoors && area < 0x80 && (module == 0x09 || module == 0x0B)) {
    last_out_x = link_x; last_out_y = link_y; last_out_area = area;
    has_last_outdoor = true;
  } else if (in_house || special) {
    dungeon_mode = false;
    if (has_last_outdoor) {
      link_x = last_out_x; link_y = last_out_y; area = last_out_area;
    } else {
      link_x = exit_pos[0]; link_y = exit_pos[1]; area = exit_pos[2];
    }
  }

  int map_palace = dungeon_mode ? dungeon_info & 0xFF : -1;
  if (map_palace != view_floor_palace) {
    view_floor_palace = map_palace;
    view_floor_offset = 0;
    view_floor_touched_at = 0;
  }

  draw_tiled(dungeon_mode ? tex_bg_stone : tex_bg_menu,
             dungeon_mode ? kSSTexStone_W : kSSTexMenu_W,
             dungeon_mode ? kSSTexStone_H : kSSTexMenu_H,
             (RectFS){0, 0, W, H},
             dungeon_mode ? COL_BG_STONE : COL_BG_MENU);
  float tab_h = 84 * u;
  float side_w = 200 * u;
  map_area_r = (RectFS){10 * u, 10 * u, W - side_w - 14 * u, H - tab_h - 14 * u};

  if (tab == TAB_ITEMS)      draw_items(map_area_r);
  else if (tab == TAB_GEAR)  draw_gear(map_area_r);
  else if (tab == TAB_SETTINGS) draw_settings(map_area_r);
  else if (dungeon_mode)     draw_dungeon(map_area_r, link_x, link_y, area & 0xFF, dungeon_info);
  else                       draw_overworld(map_area_r, link_x, link_y, area);

  draw_sidebar(W - side_w + 4 * u, 10 * u, side_w - 14 * u, H - tab_h - 14 * u, dungeon_mode);
  draw_tab_bar(tab_h);

  SDL_RenderPresent(ss_r);
}

static void destroy_textures(void) {
  SDL_Texture **texes[] = {&tex_map[0], &tex_map[1], &tex_icons, &tex_glyphs,
                           &tex_letters, &tex_face, &tex_floor, &tex_mapicons,
                           &tex_bg_menu, &tex_bg_parch, &tex_bg_stone,
                           &tex_box, &tex_pend, &tex_cryst, &tex_heartpiece};
  for (size_t i = 0; i < sizeof(texes) / sizeof(texes[0]); i++) {
    if (*texes[i]) SDL_DestroyTexture(*texes[i]);
    *texes[i] = NULL;
  }
  art_ready = false;
}

// The window surface is invalidated when the compositor resizes us; rebuild
// the renderer and let the art regenerate at the new size.
static void rebuild_renderer(int w2, int h2) {
  destroy_textures();
  if (ss_r) SDL_DestroyRenderer(ss_r);
  ss_r = SDL_CreateRenderer(ss_win, -1, SDL_RENDERER_SOFTWARE);
  if (!ss_r) {
    fprintf(stderr, "second screen: renderer rebuild failed: %s\n", SDL_GetError());
    SDL_DestroyWindow(ss_win); ss_win = NULL;
    ss_enabled = false;
    return;
  }
  W = w2; H = h2;
  u = (W < H ? W : H) / 720.0f;
  // Integer sprite scale: 3x at 1024x768, 2x at 640x480.
  ss = (W >= 1024) ? 3 : 2;
  printf("second screen resized: %dx%d (u=%.2f)\n", W, H, u);
  fflush(stdout);
}

void SecondScreenSDL_Shutdown(void) {
  ss_enabled = false;
  if (!ss_win) return;
  destroy_textures();
  SDL_DestroyRenderer(ss_r); ss_r = NULL;
  SDL_DestroyWindow(ss_win); ss_win = NULL;
}
