#include "sdl2-re/keys.h"

#include <string.h>

typedef struct SdlNamedKey {
    const char *name;
    SDL_Scancode key;
    SDL_Scancode otherKey;
    Uint16 modifier;
} SdlNamedKey;

static const SdlNamedKey g_aSdlNamedKeys[] = {
    {"left-shift", SDL_SCANCODE_LSHIFT},
    {"keypad-plus", SDL_SCANCODE_KP_PLUS}, {"keypad-minus", SDL_SCANCODE_KP_MINUS},
    {"keypad-5", SDL_SCANCODE_KP_5},
    {"up", SDL_SCANCODE_UP}, {"down", SDL_SCANCODE_DOWN},
    {"left", SDL_SCANCODE_LEFT}, {"right", SDL_SCANCODE_RIGHT},
    {"home", SDL_SCANCODE_HOME}, {"end", SDL_SCANCODE_END},
    {"page-up", SDL_SCANCODE_PAGEUP}, {"page-down", SDL_SCANCODE_PAGEDOWN},
    {"insert", SDL_SCANCODE_INSERT}, {"delete", SDL_SCANCODE_DELETE},
    {"backspace", SDL_SCANCODE_BACKSPACE}, {"tab", SDL_SCANCODE_TAB},
    {"space", SDL_SCANCODE_SPACE},
    {"enter", SDL_SCANCODE_RETURN, SDL_SCANCODE_KP_ENTER},
    {"escape", SDL_SCANCODE_ESCAPE},
    {"shift", SDL_SCANCODE_LSHIFT, SDL_SCANCODE_RSHIFT, KMOD_SHIFT},
    {"ctrl", SDL_SCANCODE_LCTRL, SDL_SCANCODE_RCTRL, KMOD_CTRL},
    {"alt", SDL_SCANCODE_LALT, SDL_SCANCODE_RALT, KMOD_ALT},
    {"alt-gr", SDL_SCANCODE_RALT, SDL_SCANCODE_UNKNOWN, KMOD_RALT},
    {"meta", SDL_SCANCODE_LGUI, SDL_SCANCODE_RGUI, KMOD_GUI},
    {"caps-lock", SDL_SCANCODE_CAPSLOCK}, {"scroll-lock", SDL_SCANCODE_SCROLLLOCK},
    {"pause", SDL_SCANCODE_PAUSE}, {"print-screen", SDL_SCANCODE_PRINTSCREEN},
    {"menu", SDL_SCANCODE_APPLICATION},
    {"f1", SDL_SCANCODE_F1}, {"f2", SDL_SCANCODE_F2}, {"f3", SDL_SCANCODE_F3},
    {"f4", SDL_SCANCODE_F4}, {"f5", SDL_SCANCODE_F5}, {"f6", SDL_SCANCODE_F6},
    {"f7", SDL_SCANCODE_F7}, {"f8", SDL_SCANCODE_F8}, {"f9", SDL_SCANCODE_F9},
    {"f10", SDL_SCANCODE_F10}, {"f11", SDL_SCANCODE_F11}, {"f12", SDL_SCANCODE_F12}
};

typedef struct SdlMouseInput {
    const char *name;
    Uint8 button;
    Sint8 wheel;
} SdlMouseInput;

static const SdlMouseInput g_aSdlMouseInputs[] = {
    {"mouse-left", SDL_BUTTON_LEFT}, {"mouse-right", SDL_BUTTON_RIGHT},
    {"mouse-middle", SDL_BUTTON_MIDDLE}, {"mouse-back", SDL_BUTTON_X1},
    {"mouse-forward", SDL_BUTTON_X2}, {"wheel-up", 0, 1}, {"wheel-down", 0, -1}
};

/* Physical fallbacks for symbols absent as unshifted keys on this layout. */
static const SdlNamedKey g_aSdlOriginalSymbols[] = {
    {"+", SDL_SCANCODE_EQUALS}, {"-", SDL_SCANCODE_MINUS},
    {",", SDL_SCANCODE_COMMA}, {".", SDL_SCANCODE_PERIOD},
    {"\\", SDL_SCANCODE_BACKSLASH}
};

/* Symbols typed with Shift on a US keyboard, and their unshifted keys. */
static const char *const g_aSdlShiftedSymbols[][2] = {
    {"!", "1"}, {"@", "2"}, {"#", "3"}, {"$", "4"}, {"%", "5"}, {"^", "6"},
    {"&", "7"}, {"*", "8"}, {"(", "9"}, {")", "0"}, {"_", "-"}, {"{", "["},
    {"}", "]"}, {"|", "\\"}, {":", ";"}, {"\"", "'"}, {"<", ","},
    {">", "."}, {"?", "/"}, {"~", "`"}
};

static const SdlNamedKey *SdlKeymapFindNamed(const SdlNamedKey *keys, size_t count,
                                             const char *name)
{
    size_t index;

    for (index = 0; index < count; index++) {
        if (strcmp(keys[index].name, name) == 0)
            return &keys[index];
    }
    return NULL;
}

/* One UTF-8 character's code point; 0 unless name is exactly one. */
static Uint32 SdlKeymapCodePoint(const char *name)
{
    const unsigned char *bytes = (const unsigned char *)name;
    Uint32 codePoint;
    int extra;
    int index;

    if (bytes[0] < 0x80) {
        codePoint = bytes[0];
        extra = 0;
    } else if ((bytes[0] & 0xe0) == 0xc0) {
        codePoint = bytes[0] & 0x1f;
        extra = 1;
    } else if ((bytes[0] & 0xf0) == 0xe0) {
        codePoint = bytes[0] & 0x0f;
        extra = 2;
    } else if ((bytes[0] & 0xf8) == 0xf0) {
        codePoint = bytes[0] & 0x07;
        extra = 3;
    } else {
        return 0;
    }
    for (index = 1; index <= extra; index++) {
        if ((bytes[index] & 0xc0) != 0x80)
            return 0;
        codePoint = (codePoint << 6) | (bytes[index] & 0x3f);
    }
    return bytes[extra + 1] == '\0' ? codePoint : 0;
}

/* Finds the key that types name on the current layout, or the mouse
 * input it names. */
int SdlResolveKeyName(const char *name, SdlKeyBinding *binding)
{
    const SdlNamedKey *named;
    Uint32 codePoint;
    size_t index;

    if (binding == NULL)
        return 0;
    SDL_zero(*binding);
    if (name == NULL || name[0] == '\0')
        return 0;
    for (index = 0; index < sizeof(g_aSdlMouseInputs) / sizeof(g_aSdlMouseInputs[0]); index++) {
        if (strcmp(g_aSdlMouseInputs[index].name, name) == 0) {
            binding->button = g_aSdlMouseInputs[index].button;
            binding->wheel = g_aSdlMouseInputs[index].wheel;
            return 1;
        }
    }

    named = SdlKeymapFindNamed(g_aSdlNamedKeys,
                               sizeof(g_aSdlNamedKeys) / sizeof(g_aSdlNamedKeys[0]), name);
    if (named != NULL) {
        binding->key = named->key;
        binding->otherKey = named->otherKey;
        return 1;
    }
    codePoint = SdlKeymapCodePoint(name);
    if (codePoint == 0)
        return 0;
    binding->key = SDL_GetScancodeFromKey((SDL_Keycode)codePoint);
    if (binding->key != SDL_SCANCODE_UNKNOWN)
        return 1;
    named = SdlKeymapFindNamed(g_aSdlOriginalSymbols,
                               sizeof(g_aSdlOriginalSymbols) / sizeof(g_aSdlOriginalSymbols[0]),
                               name);
    if (named != NULL) {
        binding->key = named->key;
        return 1;
    }
    for (index = 0; index < sizeof(g_aSdlShiftedSymbols) / sizeof(g_aSdlShiftedSymbols[0]);
         index++) {
        if (strcmp(g_aSdlShiftedSymbols[index][0], name) == 0) {
            binding->key = SDL_GetScancodeFromKey(
                (SDL_Keycode)(unsigned char)g_aSdlShiftedSymbols[index][1][0]);
            binding->modifier |= KMOD_SHIFT;
            return binding->key != SDL_SCANCODE_UNKNOWN;
        }
    }
    return 0;
}

Uint16 SdlKeyModifierMask(const char *name)
{
    const SdlNamedKey *key;
    if (name == NULL)
        return 0;
    key = SdlKeymapFindNamed(g_aSdlNamedKeys, SDL_arraysize(g_aSdlNamedKeys), name);
    return key != NULL ? key->modifier : 0;
}

const char *SdlMouseButtonName(Uint8 button)
{
    size_t i;
    for (i = 0; button != 0 && i < SDL_arraysize(g_aSdlMouseInputs); i++) {
        if (g_aSdlMouseInputs[i].button == button)
            return g_aSdlMouseInputs[i].name;
    }
    return NULL;
}
