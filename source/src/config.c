#include "config.h"
#include "types.h"
#include <stdio.h>
#include <stddef.h>
#include <errno.h>
#include <sys/stat.h>
#include <unistd.h>
#include <string.h>
#include <SDL.h>
#include "features.h"
#include "util.h"

enum {
  kKeyMod_ScanCode = 0x200,
  kKeyMod_Alt = 0x400,
  kKeyMod_Shift = 0x800,
  kKeyMod_Ctrl = 0x1000,
};

Config g_config;
static const char *g_config_filename = "zelda3.ini";

#define REMAP_SDL_KEYCODE(key) ((key) & SDLK_SCANCODE_MASK ? kKeyMod_ScanCode : 0) | (key) & (kKeyMod_ScanCode - 1)
#define _(x) REMAP_SDL_KEYCODE(x)
#define S(x) REMAP_SDL_KEYCODE(x) | kKeyMod_Shift
#define A(x) REMAP_SDL_KEYCODE(x) | kKeyMod_Alt
#define C(x) REMAP_SDL_KEYCODE(x) | kKeyMod_Ctrl
#define N 0
static const uint16 kDefaultKbdControls[kKeys_Total] = {
  0,
  // Controls
  _(SDLK_UP), _(SDLK_DOWN), _(SDLK_LEFT), _(SDLK_RIGHT), _(SDLK_RSHIFT), _(SDLK_RETURN), _(SDLK_x), _(SDLK_z), _(SDLK_s), _(SDLK_a), _(SDLK_c), _(SDLK_v),
  // LoadState
  _(SDLK_F1), _(SDLK_F2), _(SDLK_F3), _(SDLK_F4), _(SDLK_F5), _(SDLK_F6), _(SDLK_F7), _(SDLK_F8), _(SDLK_F9), _(SDLK_F10), N, N, N, N, N, N, N, N, N, N,
  // SaveState
  S(SDLK_F1), S(SDLK_F2), S(SDLK_F3), S(SDLK_F4), S(SDLK_F5), S(SDLK_F6), S(SDLK_F7), S(SDLK_F8), S(SDLK_F9), S(SDLK_F10), N, N, N, N, N, N, N, N, N, N,
  // Replay State
  C(SDLK_F1), C(SDLK_F2), C(SDLK_F3), C(SDLK_F4), C(SDLK_F5), C(SDLK_F6), C(SDLK_F7), C(SDLK_F8), C(SDLK_F9), C(SDLK_F10), N, N, N, N, N, N, N, N, N, N,
  // Load Ref State
  N, N, N, N, N, N, N, N, N, N, N, N, N, N, N, N, N, N, N, N,
  // Replay Ref State
  N, N, N, N, N, N, N, N, N, N, N, N, N, N, N, N, N, N, N, N,
  // CheatLife, CheatKeys, CheatEquipment, CheatWalkThroughWalls
  _(SDLK_w), _(SDLK_o), S(SDLK_w), C(SDLK_e),
  // ClearKeyLog, StopReplay, Fullscreen, Reset, Pause, PauseDimmed, Turbo, ReplayTurbo, WindowBigger, WindowSmaller, DisplayPerf, ToggleRenderer
  _(SDLK_k), _(SDLK_l), A(SDLK_RETURN), C(SDLK_r), S(SDLK_p), _(SDLK_p), _(SDLK_TAB), _(SDLK_t), N, N, _(SDLK_f), _(SDLK_r),
};
#undef _
#undef A
#undef C
#undef S
#undef N

typedef struct KeyNameId {
  const char *name;
  uint16 id, size;
} KeyNameId;

#define M(n) {#n, kKeys_##n, kKeys_##n##_Last - kKeys_##n + 1}
#define S(n) {#n, kKeys_##n, 1}
static const KeyNameId kKeyNameId[] = {
  {"Null", kKeys_Null, 65535},
  M(Controls), M(Load), M(Save), M(Replay), M(LoadRef), M(ReplayRef),
  S(CheatLife), S(CheatKeys), S(CheatEquipment), S(CheatWalkThroughWalls),
  S(ClearKeyLog), S(StopReplay), S(Fullscreen), S(Reset),
  S(Pause), S(PauseDimmed), S(Turbo), S(ReplayTurbo), S(WindowBigger), S(WindowSmaller), S(VolumeUp), S(VolumeDown), S(DisplayPerf), S(ToggleRenderer),
};
#undef S
#undef M
typedef struct KeyMapHashEnt {
  uint16 key, cmd, next;
} KeyMapHashEnt;

static uint16 keymap_hash_first[255];
static KeyMapHashEnt *keymap_hash;
static int keymap_hash_size;
static bool has_keynameid[countof(kKeyNameId)];

static bool KeyMapHash_Add(uint16 key, uint16 cmd) {
  if ((keymap_hash_size & 0xff) == 0) {
    if (keymap_hash_size > 10000)
      Die("Too many keys");
    keymap_hash = realloc(keymap_hash, sizeof(KeyMapHashEnt) * (keymap_hash_size + 256));
  }
  int i = keymap_hash_size++;
  KeyMapHashEnt *ent = &keymap_hash[i];
  ent->key = key;
  ent->cmd = cmd;
  ent->next = 0;
  int j = (uint32)key % 255;

  uint16 *cur = &keymap_hash_first[j];
  while (*cur) {
    KeyMapHashEnt *ent = &keymap_hash[*cur - 1];
    if (ent->key == key)
      return false;
    cur = &ent->next;
  }
  *cur = i + 1;
  return true;
}

static int KeyMapHash_Find(uint16 key) {
  int i = keymap_hash_first[key % 255];
  while (i) {
    KeyMapHashEnt *ent = &keymap_hash[i - 1];
    if (ent->key == key)
      return ent->cmd;
    i = ent->next;
  }
  return 0;
}

int FindCmdForSdlKey(SDL_Keycode code, SDL_Keymod mod) {
  if (code & ~(SDLK_SCANCODE_MASK | 0x1ff))
    return 0;
  int key = 0;
  if (code != SDLK_LALT && code != SDLK_RALT)
    key |=  mod & KMOD_ALT ? kKeyMod_Alt : 0;
  if (code != SDLK_LCTRL && code != SDLK_RCTRL)
    key |= mod & KMOD_CTRL ? kKeyMod_Ctrl : 0;
  if (code != SDLK_LSHIFT && code != SDLK_RSHIFT)
    key |= mod & KMOD_SHIFT ? kKeyMod_Shift : 0;
  key |= REMAP_SDL_KEYCODE(code);
  return KeyMapHash_Find(key);
}

static void ParseKeyArray(char *value, int cmd, int size) {
  char *s;
  int i = 0;
  for (; i < size && (s = NextDelim(&value, ',')) != NULL; i++, cmd += (cmd != 0)) {
    if (*s == 0)
      continue;
    int key_with_mod = 0;
    for (;;) {
      if (StringStartsWithNoCase(s, "Shift+")) {
        key_with_mod |= kKeyMod_Shift, s += 6;
      } else if (StringStartsWithNoCase(s, "Ctrl+")) {
        key_with_mod |= kKeyMod_Ctrl, s += 5;
      } else if (StringStartsWithNoCase(s, "Alt+")) {
        key_with_mod |= kKeyMod_Alt, s += 4;
      } else {
        break;
      }
    }
    SDL_Keycode key = SDL_GetKeyFromName(s);
    if (key == SDLK_UNKNOWN) {
      fprintf(stderr, "Unknown key: '%s'\n", s);
      continue;
    }
    if (!KeyMapHash_Add(key_with_mod | REMAP_SDL_KEYCODE(key), cmd))
      fprintf(stderr, "Duplicate key: '%s'\n", s);
  }
}

typedef struct GamepadMapEnt {
  uint32 modifiers;
  uint16 cmd, next;
} GamepadMapEnt;

static uint16 joymap_first[kGamepadBtn_Count];
static GamepadMapEnt *joymap_ents;
static int joymap_size, joymap_cap;
static bool has_joypad_controls;

static int CountBits32(uint32 n) {
  int count = 0;
  for (; n != 0; count++)
    n &= (n - 1);
  return count;
}

static void GamepadMap_Add(int button, uint32 modifiers, uint16 cmd) {
  if (joymap_size >= joymap_cap) {
    if (joymap_size > 1000)
      Die("Too many joypad keys");
    int new_cap = joymap_cap ? joymap_cap * 2 : 64;
    joymap_ents = realloc(joymap_ents, sizeof(GamepadMapEnt) * new_cap);
    if (!joymap_ents) Die("realloc failure");
    joymap_cap = new_cap;
  }
  uint16 *p = &joymap_first[button];
  // Insert it as early as possible but before after any entry with more modifiers.
  int cb = CountBits32(modifiers);
  while (*p && cb < CountBits32(joymap_ents[*p - 1].modifiers))
    p = &joymap_ents[*p - 1].next;
  int i = joymap_size++;
  GamepadMapEnt *ent = &joymap_ents[i];
  ent->modifiers = modifiers;
  ent->cmd = cmd;
  ent->next = *p;
  *p = i + 1;
}

static bool IsGamepadControlCommand(int command) {
  return command >= kKeys_Controls && command <= kKeys_Controls_Last;
}

// Report the effective unmodified button for each joypad command (0xff = none).
void GamepadMap_GetControls(uint8 *out) {
  memset(out, 0xff, kGamepadControlCount);
  for (int button = 0; button < kGamepadBtn_Count; button++) {
    int command = FindCmdForGamepadButton(button, 0);
    if (IsGamepadControlCommand(command) && out[command - kKeys_Controls] == 0xff)
      out[command - kKeys_Controls] = button;
  }
}

static void GamepadMap_ClearBindings(unsigned updates) {
  for (int b = 0; b < kGamepadBtn_Count; b++) {
    uint16 *p = &joymap_first[b];
    while (*p) {
      GamepadMapEnt *ent = &joymap_ents[*p - 1];
      bool clear = ((updates & kGamepadUpdateControls) && IsGamepadControlCommand(ent->cmd)) ||
                   ((updates & kGamepadUpdateTurbo) && ent->cmd == kKeys_Turbo);
      if (clear && ent->modifiers == 0)
        *p = ent->next;
      else
        p = &ent->next;
    }
  }
  // Compact surviving entries so repeated remapping reclaims removed slots.
  if (joymap_size > 0 && joymap_ents) {
    GamepadMapEnt *compacted = malloc(sizeof(GamepadMapEnt) * joymap_cap);
    if (compacted) {
      int new_size = 0;
      for (int b = 0; b < kGamepadBtn_Count; b++) {
        uint16 *dst_p = &joymap_first[b];
        for (int e = joymap_first[b]; e != 0; e = joymap_ents[e - 1].next) {
          compacted[new_size] = joymap_ents[e - 1];
          *dst_p = (uint16)(new_size + 1);
          dst_p = &compacted[new_size].next;
          new_size++;
        }
        *dst_p = 0;
      }
      memcpy(joymap_ents, compacted, sizeof(GamepadMapEnt) * new_size);
      joymap_size = new_size;
      free(compacted);
    }
  }
}

// Rebind the 12 joypad commands, leaving other gamepad mappings untouched.
void GamepadMap_SetControls(const uint8 *btns) {
  GamepadMap_ClearBindings(kGamepadUpdateControls);
  for (int i = 0; i < kGamepadControlCount; i++)
    if (btns[i] < kGamepadBtn_Count)
      GamepadMap_Add(btns[i], 0, kKeys_Controls + i);
}

int GamepadMap_GetTurboButton(void) {
  for (int button = 0; button < kGamepadBtn_Count; button++)
    if (FindCmdForGamepadButton(button, 0) == kKeys_Turbo)
      return button;
  return kGamepadBtn_Invalid;
}

void GamepadMap_SetTurboButton(int button) {
  GamepadMap_ClearBindings(kGamepadUpdateTurbo);
  if (button >= 0 && button < kGamepadBtn_Count)
    GamepadMap_Add(button, 0, kKeys_Turbo);
}

int FindCmdForGamepadButton(int button, uint32 modifiers) {
  int shortcut = 0;
  for (int e = joymap_first[button]; e != 0;) {
    const GamepadMapEnt *ent = &joymap_ents[e - 1];
    e = ent->next;
    if ((modifiers & ent->modifiers) != ent->modifiers)
      continue;
    // Chords take priority. A plain control wins over a plain shortcut.
    if (ent->modifiers || IsGamepadControlCommand(ent->cmd))
      return ent->cmd;
    if (!shortcut)
      shortcut = ent->cmd;
  }
  return shortcut;
}

static int ParseGamepadButtonName(const char **value) {
  const char *s = *value;
  // Longest substring first
  static const char *const kGamepadKeyNames[] = {
    "Back", "Guide", "Start", "L3", "R3",
    "L1", "R1", "DpadUp", "DpadDown", "DpadLeft", "DpadRight", "L2", "R2",
    "Lb", "Rb", "A", "B", "X", "Y"
  };
  static const uint8 kGamepadKeyIds[] = {
    kGamepadBtn_Back, kGamepadBtn_Guide, kGamepadBtn_Start, kGamepadBtn_L3, kGamepadBtn_R3,
    kGamepadBtn_L1, kGamepadBtn_R1, kGamepadBtn_DpadUp, kGamepadBtn_DpadDown, kGamepadBtn_DpadLeft, kGamepadBtn_DpadRight, kGamepadBtn_L2, kGamepadBtn_R2,
    kGamepadBtn_L1, kGamepadBtn_R1, kGamepadBtn_A, kGamepadBtn_B, kGamepadBtn_X, kGamepadBtn_Y,
  };
  for (size_t i = 0; i != countof(kGamepadKeyNames); i++) {
    const char *r = StringStartsWithNoCase(s, kGamepadKeyNames[i]);
    if (r) {
      *value = r;
      return kGamepadKeyIds[i];
    }
  }
  return kGamepadBtn_Invalid;
}

static const uint8 kDefaultGamepadCmds[] = {
  kGamepadBtn_DpadUp, kGamepadBtn_DpadDown, kGamepadBtn_DpadLeft, kGamepadBtn_DpadRight, kGamepadBtn_Back, kGamepadBtn_Start,
  kGamepadBtn_A, kGamepadBtn_B, kGamepadBtn_X, kGamepadBtn_Y, kGamepadBtn_L1, kGamepadBtn_R1,
};

static void ParseGamepadArray(char *value, int cmd, int size) {
  char *s;
  int i = 0;
  for (; i < size && (s = NextDelim(&value, ',')) != NULL; i++, cmd += (cmd != 0)) {
    if (*s == 0)
      continue;
    uint32 modifiers = 0;
    const char *ss = s;
    for (;;) {
      int button = ParseGamepadButtonName(&ss);
      if (button == kGamepadBtn_Invalid) BAD: {
        fprintf(stderr, "Unknown gamepad button: '%s'\n", s);
        break;
      }
      while (*ss == ' ' || *ss == '\t') ss++;
      if (*ss == '+') {
        ss++;
        modifiers |= 1 << button;
      } else if (*ss == 0) {
        GamepadMap_Add(button, modifiers, cmd);
        break;
      } else
        goto BAD;
    }
  }
}

static void RegisterDefaultKeys() {
  for (int i = 1; i < countof(kKeyNameId); i++) {
    if (!has_keynameid[i]) {
      int size = kKeyNameId[i].size, k = kKeyNameId[i].id;
      for (int j = 0; j < size; j++, k++)
        KeyMapHash_Add(kDefaultKbdControls[k], k);
    }
  }
  if (!has_joypad_controls) {
    for (int i = 0; i < countof(kDefaultGamepadCmds); i++)
      GamepadMap_Add(kDefaultGamepadCmds[i], 0, kKeys_Controls + i);
  }
}

static int GetIniSection(const char *s) {
  if (StringEqualsNoCase(s, "[KeyMap]"))
    return 0;
  if (StringEqualsNoCase(s, "[Graphics]"))
    return 1;
  if (StringEqualsNoCase(s, "[Sound]"))
    return 2;
  if (StringEqualsNoCase(s, "[General]"))
    return 3;
  if (StringEqualsNoCase(s, "[Features]"))
    return 4;
  if (StringEqualsNoCase(s, "[GamepadMap]"))
    return 5;
  return -1;
}

bool ParseBool(const char *value, bool *result) {
  bool rv = false;
  switch (*value++ | 32) {
  case '0': if (*value == 0) break; return false;
  case 'f': if (StringEqualsNoCase(value, "alse")) break; return false;
  case 'n': if (StringEqualsNoCase(value, "o")) break; return false;
  case 'o':
    rv = (*value | 32) == 'n';
    if (StringEqualsNoCase(value, rv ? "n" : "ff")) break;
    return false;
  case '1': rv = true; if (*value == 0) break; return false;
  case 'y': rv = true; if (StringEqualsNoCase(value, "es")) break; return false;
  case 't': rv = true; if (StringEqualsNoCase(value, "rue")) break; return false;
  default: return false;
  }
  if (result) {
    *result = rv;
    return true;
  }
  return rv;
}

static bool ParseBoolBit(const char *value, uint32 *data, uint32 mask) {
  bool tmp;
  if (!ParseBool(value, &tmp))
    return false;
  *data = *data & ~mask | (tmp ? mask : 0);
  return true;
}

static bool HandleIniConfig(int section, const char *key, char *value) {
  if (section == 0) {
    for (int i = 0; i < countof(kKeyNameId); i++) {
      if (StringEqualsNoCase(key, kKeyNameId[i].name)) {
        has_keynameid[i] = true;
        ParseKeyArray(value, kKeyNameId[i].id, kKeyNameId[i].size);
        return true;
      }
    }
  } else if (section == 5) {
    for (int i = 0; i < countof(kKeyNameId); i++) {
      if (StringEqualsNoCase(key, kKeyNameId[i].name)) {
        if (kKeyNameId[i].id == kKeys_Controls) {
          if (has_joypad_controls)
            GamepadMap_ClearBindings(kGamepadUpdateControls);
          has_joypad_controls = true;
        } else if (kKeyNameId[i].id == kKeys_Turbo && !strchr(value, '+')) {
          GamepadMap_ClearBindings(kGamepadUpdateTurbo);
        }
        ParseGamepadArray(value, kKeyNameId[i].id, kKeyNameId[i].size);
        return true;
      }
    }
  } else if (section == 1) {
    if (StringEqualsNoCase(key, "WindowSize")) {
      char *s;
      if (StringEqualsNoCase(value, "Auto")){
        g_config.window_width  = 0;
        g_config.window_height = 0;
        return true;
      }
      while ((s = NextDelim(&value, 'x')) != NULL) {
        if(g_config.window_width == 0) {
          g_config.window_width = atoi(s);
        } else {
          g_config.window_height = atoi(s);
          return true;
        }
      }
    } else if (StringEqualsNoCase(key, "EnhancedMode7")) {
      return ParseBool(value, &g_config.enhanced_mode7);
    } else if (StringEqualsNoCase(key, "NewRenderer")) {
      return ParseBool(value, &g_config.new_renderer);
    } else if (StringEqualsNoCase(key, "IgnoreAspectRatio")) {
      return ParseBool(value, &g_config.ignore_aspect_ratio);
    } else if (StringEqualsNoCase(key, "Fullscreen")) {
      g_config.fullscreen = (uint8)strtol(value, (char**)NULL, 10);
      return true;
    } else if (StringEqualsNoCase(key, "WindowScale")) {
      g_config.window_scale = (uint8)strtol(value, (char**)NULL, 10);
      return true;
    } else if (StringEqualsNoCase(key, "OutputMethod")) {
      g_config.output_method = StringEqualsNoCase(value, "SDL-Software") ? kOutputMethod_SDLSoftware :
                               StringEqualsNoCase(value, "OpenGL") ? kOutputMethod_OpenGL : 
                               StringEqualsNoCase(value, "OpenGL ES") ? kOutputMethod_OpenGL_ES :
                                                                        kOutputMethod_SDL;
      return true;
    } else if (StringEqualsNoCase(key, "LinearFiltering")) {
      return ParseBool(value, &g_config.linear_filtering);
    } else if (StringEqualsNoCase(key, "CrtFilter")) {
      return ParseBool(value, &g_config.crt_filter);
    } else if (StringEqualsNoCase(key, "NoSpriteLimits")) {
      return ParseBool(value, &g_config.no_sprite_limits);
    } else if (StringEqualsNoCase(key, "LinkGraphics")) {
      g_config.link_graphics = value;
      return true;
    } else if (StringEqualsNoCase(key, "Shader")) {
      g_config.shader = *value ? value : NULL;
      return true;
    } else if (StringEqualsNoCase(key, "DimFlashes")) {
      return ParseBoolBit(value, &g_config.features0, kFeatures0_DimFlashes);
    }
  } else if (section == 2) {
    if (StringEqualsNoCase(key, "EnableAudio")) {
      return ParseBool(value, &g_config.enable_audio);
    } else if (StringEqualsNoCase(key, "AudioFreq")) {
      g_config.audio_freq = (uint16)strtol(value, (char**)NULL, 10);
      return true;
    } else if (StringEqualsNoCase(key, "AudioChannels")) {
      g_config.audio_channels = (uint8)strtol(value, (char**)NULL, 10);
      return true;
    } else if (StringEqualsNoCase(key, "AudioSamples")) {
      g_config.audio_samples = (uint16)strtol(value, (char**)NULL, 10);
      return true;
    } else if (StringEqualsNoCase(key, "EnableMSU")) {
        if (StringEqualsNoCase(value, "opuz"))
        g_config.enable_msu = kMsuEnabled_Opuz;
      else if (StringEqualsNoCase(value, "deluxe"))
        g_config.enable_msu = kMsuEnabled_MsuDeluxe;
      else if (StringEqualsNoCase(value, "deluxe-opuz"))
        g_config.enable_msu = kMsuEnabled_MsuDeluxe | kMsuEnabled_Opuz;
      else 
        return ParseBool(value, (bool*)&g_config.enable_msu);
      return true;
    } else if (StringEqualsNoCase(key, "MSUPath")) {
      g_config.msu_path = value;
      return true;
    } else if (StringEqualsNoCase(key, "MSUVolume")) {
      g_config.msuvolume = atoi(value);
      return true;
    } else if (StringEqualsNoCase(key, "ResumeMSU")) {
      return ParseBool(value, &g_config.resume_msu);
    }
  } else if (section == 3) {
    if (StringEqualsNoCase(key, "Autosave")) {
      g_config.autosave = (bool)strtol(value, (char**)NULL, 10);
      return true;
    } else if (StringEqualsNoCase(key, "ExtendedAspectRatio")) {
      // Accept legacy settings files. This port always renders the 4:3 game view.
      return true;
    } else if (StringEqualsNoCase(key, "DisplayPerfInTitle")) {
      return ParseBool(value, &g_config.display_perf_title);
    } else if (StringEqualsNoCase(key, "DisableFrameDelay")) {
      return ParseBool(value, &g_config.disable_frame_delay);
    } else if (StringEqualsNoCase(key, "Language")) {
      g_config.language = value;
      return true;
    } else if (StringEqualsNoCase(key, "SecondScreenXItemRing") ||
               StringEqualsNoCase(key, "SecondScreenSwap") ||
               StringEqualsNoCase(key, "SecondScreenCrt")) {
      return true;  // read by the second-screen UI only, the engine ignores it
    }
  } else if (section == 4) {
    if (StringEqualsNoCase(key, "ItemSwitchLR")) {
      return ParseBoolBit(value, &g_config.features0, kFeatures0_SwitchLR);
    } else if (StringEqualsNoCase(key, "ItemSwitchLRLimit")) {
      return ParseBoolBit(value, &g_config.features0, kFeatures0_SwitchLRLimit);
    } else if (StringEqualsNoCase(key, "TurnWhileDashing")) {
      return ParseBoolBit(value, &g_config.features0, kFeatures0_TurnWhileDashing);
    } else if (StringEqualsNoCase(key, "MirrorToDarkworld")) {
      return ParseBoolBit(value, &g_config.features0, kFeatures0_MirrorToDarkworld);
    } else if (StringEqualsNoCase(key, "CollectItemsWithSword")) {
      return ParseBoolBit(value, &g_config.features0, kFeatures0_CollectItemsWithSword);
    } else if (StringEqualsNoCase(key, "BreakPotsWithSword")) {
      return ParseBoolBit(value, &g_config.features0, kFeatures0_BreakPotsWithSword);
    } else if (StringEqualsNoCase(key, "DisableLowHealthBeep")) {
      return ParseBoolBit(value, &g_config.features0, kFeatures0_DisableLowHealthBeep);
    } else if (StringEqualsNoCase(key, "SkipIntroOnKeypress")) {
      return ParseBoolBit(value, &g_config.features0, kFeatures0_SkipIntroOnKeypress);
    } else if (StringEqualsNoCase(key, "ShowMaxItemsInYellow")) {
      return ParseBoolBit(value, &g_config.features0, kFeatures0_ShowMaxItemsInYellow);
    } else if (StringEqualsNoCase(key, "MoreActiveBombs")) {
      return ParseBoolBit(value, &g_config.features0, kFeatures0_MoreActiveBombs);
    } else if (StringEqualsNoCase(key, "CarryMoreRupees")) {
      return ParseBoolBit(value, &g_config.features0, kFeatures0_CarryMoreRupees);
    } else if (StringEqualsNoCase(key, "MiscBugFixes")) {
      return ParseBoolBit(value, &g_config.features0, kFeatures0_MiscBugFixes);
    } else if (StringEqualsNoCase(key, "GameChangingBugFixes")) {
      return ParseBoolBit(value, &g_config.features0, kFeatures0_GameChangingBugFixes);
    } else if (StringEqualsNoCase(key, "CancelBirdTravel")) {
      return ParseBoolBit(value, &g_config.features0, kFeatures0_CancelBirdTravel);
    }
  }
  return false;
}

static bool ParseOneConfigFile(const char *filename, int depth) {
  char *filedata = (char*)ReadWholeFile(filename, NULL), *p;
  if (!filedata)
    return false;
  
  int section = -2;
  g_config.memory_buffer = filedata;

  for (int lineno = 1; (p = NextLineStripComments(&filedata)) != NULL; lineno++) {
    if (*p == 0)
      continue; // empty line
    if (*p == '[') {
      section = GetIniSection(p);
      if (section < 0)
        fprintf(stderr, "%s:%d: Invalid .ini section %s\n", filename, lineno, p);
    } else if (*p == '!' && SkipPrefix(p + 1, "include ")) {
      char *tt = p + 8;
      char *new_filename = ReplaceFilenameWithNewPath(filename, NextPossiblyQuotedString(&tt));
      if (depth > 10 || !ParseOneConfigFile(new_filename, depth + 1))
        fprintf(stderr, "Warning: Unable to read %s\n", new_filename);
      free(new_filename);
    } else if (section == -2) {
      fprintf(stderr, "%s:%d: Expecting [section]\n", filename, lineno);
    } else {
      char *v = SplitKeyValue(p);
      if (v == NULL) {
        fprintf(stderr, "%s:%d: Expecting 'key=value'\n", filename, lineno);
        continue;
      }
      if (section >= 0 && !HandleIniConfig(section, p, v))
        fprintf(stderr, "%s:%d: Can't parse '%s'\n", filename, lineno, p);
    }
  }
  return true;
}

void ParseConfigFile(const char *filename) {
  g_config.msuvolume = 100;  // default msu volume, 100%
  g_config.ignore_aspect_ratio = true;  // default to filling the 4:3 panel (CRT aspect ratio)

  if (!filename && ParseOneConfigFile("zelda3.user.ini", 0)) {
    g_config_filename = "zelda3.user.ini";
  } else {
    g_config_filename = filename ? filename : "zelda3.ini";
    if (!ParseOneConfigFile(g_config_filename, 0))
      fprintf(stderr, "Warning: Unable to read config file %s\n", g_config_filename);
  }
  RegisterDefaultKeys();
}

static const char *SkipIniSpace(const char *p, const char *end) {
  while (p < end && (*p == ' ' || *p == '\t'))
    p++;
  return p;
}

static const char *TrimIniSpace(const char *start, const char *p) {
  while (p > start && (p[-1] == ' ' || p[-1] == '\t' || p[-1] == '\r'))
    p--;
  return p;
}

static bool RewriteConfigValue(char **contents, size_t *length,
                               const char *section, const char *key, const char *value,
                               bool preserve_chords) {
  size_t size = *length;
  const char *begin = *contents ? *contents : "";
  const char *end = begin + size;
  const char *first_nl = memchr(begin, '\n', size);
  const char *newline = first_nl && first_nl > begin && first_nl[-1] == '\r' ? "\r\n" : "\n";
  size_t section_len = strlen(section), key_len = strlen(key);
  bool in_section = false;
  const char *value_start = NULL, *value_end = NULL;
  for (const char *line = begin; line < end;) {
    const char *nl = memchr(line, '\n', end - line);
    const char *line_end = nl ? nl : end;
    const char *comment = memchr(line, '#', line_end - line);
    const char *start = SkipIniSpace(line, line_end);
    const char *limit = TrimIniSpace(start, comment ? comment : line_end);

    if (*start == '[') {
      in_section = limit - start == (ptrdiff_t)section_len &&
                   !SDL_strncasecmp(start, section, section_len);
    } else if (limit - start >= 9 && !memcmp(start, "!include ", 9)) {
      // Settings read from the include may override earlier lines in this file.
      value_start = value_end = NULL;
    } else if (in_section && limit - start > (ptrdiff_t)key_len &&
               !SDL_strncasecmp(start, key, key_len)) {
      const char *equals = SkipIniSpace(start + key_len, limit);
      if (equals < limit && *equals == '=') {
        if (preserve_chords && memchr(equals + 1, '+', limit - (equals + 1))) {
          // Leave the original chord intact and write the plain binding later.
          value_start = value_end = NULL;
          line = nl ? nl + 1 : end;
          continue;
        }
        const char *after = comment ? comment : line_end;
        value_start = SkipIniSpace(equals + 1, after);
        value_end = TrimIniSpace(value_start, after);
        if (value_start == after)
          value_start = value_end = equals + 1;
      }
    }
    line = nl ? nl + 1 : end;
  }

  char *out = malloc(size + section_len + key_len + strlen(value) + 10);
  if (!out)
    return false;
  if (value_start) {
    size_t prefix = value_start - begin;
    size_t value_len = strlen(value);
    size_t suffix = end - value_end;
    memcpy(out, begin, prefix);
    memcpy(out + prefix, value, value_len);
    memcpy(out + prefix + value_len, value_end, suffix);
    *length = prefix + value_len + suffix;
    out[*length] = 0;
  } else {
    memcpy(out, begin, size);
    char *p = out + size;
    if (size && end[-1] != '\n')
      p += sprintf(p, "%s", newline);
    if (!in_section)
      p += sprintf(p, "%s%s", section, newline);
    p += sprintf(p, "%s = %s%s", key, value, newline);
    *length = p - out;
  }
  free(*contents);
  *contents = out;
  return true;
}

typedef struct ConfigEdit {
  const char *key;
  const char *value;
  bool preserve_chords;
} ConfigEdit;

static bool WriteConfigEdits(const char *section, const ConfigEdit *edits, size_t count) {
  // Resolve existing symlinks so replacing the file keeps the link in place.
  char *resolved = realpath(g_config_filename, NULL);
  struct stat original;
  if (!resolved && (errno != ENOENT || lstat(g_config_filename, &original) == 0))
    return false;
  const char *path = resolved ? resolved : g_config_filename;
  size_t size = 0;
  char *contents = NULL;
  bool ok = false;
  if (resolved) {
    if (stat(path, &original) != 0 || !S_ISREG(original.st_mode))
      goto done;
    contents = (char *)ReadWholeFile(path, &size);
    if (!contents || memchr(contents, 0, size))
      goto done;
  }

  for (size_t i = 0; i < count; i++) {
    if (!RewriteConfigValue(&contents, &size, section, edits[i].key,
                            edits[i].value, edits[i].preserve_chords))
      goto done;
  }

  size_t temp_len = strlen(path) + sizeof(".tmp.XXXXXX");
  char *temp = malloc(temp_len);
  if (!temp)
    goto done;
  snprintf(temp, temp_len, "%s.tmp.XXXXXX", path);
  int fd = mkstemp(temp);
  if (fd < 0) {
    free(temp);
    goto done;
  }

  FILE *file = fdopen(fd, "wb");
  if (file) {
    ok = fwrite(contents, 1, size, file) == size;
    if (ok && resolved)
      ok = fchmod(fd, original.st_mode & 0777) == 0;
    ok = ok && fflush(file) == 0 && fsync(fd) == 0;
    if (fclose(file) != 0)
      ok = false;
    if (ok)
      ok = rename(temp, path) == 0;
  } else {
    close(fd);
  }
  if (!ok)
    unlink(temp);
  free(temp);

done:
  free(contents);
  free(resolved);
  return ok;
}

bool WriteConfigValue(const char *section, const char *key, const char *value) {
  ConfigEdit edit = {key, value, false};
  return WriteConfigEdits(section, &edit, 1);
}

bool WriteGamepadBindings(const int *bindings, unsigned updates) {
  static const char *const kButtonNames[kGamepadBtn_Count] = {
    "A", "B", "X", "Y", "Back", "Guide", "Start", "L3", "R3",
    "L1", "R1", "DpadUp", "DpadDown", "DpadLeft", "DpadRight", "L2", "R2",
  };
  ConfigEdit edits[2];
  size_t count = 0;
  char controls[kGamepadControlCount * sizeof("DpadRight, ")];
  if (updates & kGamepadUpdateControls) {
    char *p = controls;
    for (int i = 0; i < kGamepadControlCount; i++) {
      int button = bindings[i];
      p += sprintf(p, "%s%s", i == 0 ? "" : ", ",
                   button >= 0 && button < kGamepadBtn_Count ? kButtonNames[button] : "");
    }
    edits[count++] = (ConfigEdit){"Controls", controls, true};
  }
  if (updates & kGamepadUpdateTurbo) {
    int button = bindings[kGamepadBindingTurbo];
    const char *value = button >= 0 && button < kGamepadBtn_Count ? kButtonNames[button] : "";
    edits[count++] = (ConfigEdit){"Turbo", value, true};
  }
  return count == 0 || WriteConfigEdits("[GamepadMap]", edits, count);
}
