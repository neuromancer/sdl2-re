#include "sdl2-re/bindings.h"

#include <algorithm>
#include <cstring>

namespace sdl2re {
namespace {
// Resolve the symbolic input names emitted by the Slint capture dialog using
// wc1-re's SDL key-name and keyboard-layout rules.
struct SdlKeyBinding {
    SDL_Scancode key{}, otherKey{};
    Uint16 modifier{};
    Uint8 button{};
    Sint8 wheel{};
};
typedef struct SdlNamedKey {
    const char *name;
    SDL_Scancode key;
    SDL_Scancode otherKey;
    Uint16 modifier;
} SdlNamedKey;

static const SdlNamedKey g_aSdlNamedKeys[] = {
    {"left-shift", SDL_SCANCODE_LSHIFT}, {"keypad-plus", SDL_SCANCODE_KP_PLUS},
    {"keypad-minus", SDL_SCANCODE_KP_MINUS},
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

/* The original keys' symbols where a layout lacks them as unshifted keys,
 * such as "+" on a US keyboard: keep the key the game has always read. */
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
static int SdlKeymapResolveKey(const char *name, SdlKeyBinding *binding)
{
    const SdlNamedKey *named;
    Uint32 codePoint;
    size_t index;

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


int modifierMask(std::string_view name)
{
    for (const auto &entry : g_aSdlNamedKeys)
        if (entry.name == name) return entry.modifier;
    return 0;
}

SdlKeyBinding resolve(const Binding &binding)
{
    SdlKeyBinding result;
    if (binding.input.starts_with("scan-")) {
        result.key = SDL_GetScancodeFromName(binding.input.c_str() + 5);
    } else {
        SdlKeymapResolveKey(binding.input.c_str(), &result);
        // SDL can supply names for physical keys even before a window exists.
        if (result.key == SDL_SCANCODE_UNKNOWN && binding.input.size() == 1)
            result.key = SDL_GetScancodeFromName(binding.input.c_str());
    }
    result.modifier |= modifierMask(binding.modifier);
    return result;
}

bool sameBinding(const Binding &a, const Binding &b)
{
    if (a == b) return true;
    const auto left = resolve(a), right = resolve(b);
    if (left.key == SDL_SCANCODE_UNKNOWN || right.key == SDL_SCANCODE_UNKNOWN || left.modifier != right.modifier)
        return false;
    return left.key == right.key || left.key == right.otherKey || left.otherKey == right.key ||
        (left.otherKey != SDL_SCANCODE_UNKNOWN && left.otherKey == right.otherKey);
}

bool hasModifiers(int pressed, int required)
{
    for (int group : {KMOD_CTRL, KMOD_SHIFT, KMOD_ALT, KMOD_GUI}) {
        const int bits = required & group;
        if (bits && !(pressed & bits)) return false;
    }
    return true;
}

int match(const Binding &binding, SDL_Keysym key)
{
    const auto resolved = resolve(binding);
    if (resolved.key == SDL_SCANCODE_UNKNOWN ||
        (resolved.key != key.scancode && resolved.otherKey != key.scancode)) return -1;
    if (!binding.modifier.empty() && !modifierMask(binding.modifier)) return -1;
    if (!hasModifiers(key.mod, resolved.modifier)) return -1;
    return resolved.modifier;
}
} // namespace

bool Bindings::assignKey(size_t row, size_t slot, const Binding &binding)
{
    if (row >= keys.size() || slot > keys[row].size() || slot >= std::max<size_t>(2, actions[row].defaults.size()) ||
        binding.input.empty()) return false;
    auto equivalent = [&](const Binding &other) { return sameBinding(binding, other); };
    if (std::any_of(keys[row].begin(), keys[row].end(), equivalent)) return false;
    for (size_t i = 0; i < keys.size(); ++i)
        if (i != row) std::erase_if(keys[i], equivalent);
    if (slot == keys[row].size()) keys[row].push_back(binding);
    else keys[row][slot] = binding;
    return true;
}

InputState::InputState(const Bindings &bindings)
    : bindings(bindings), counts(bindings.actions.size()), analog(bindings.axes.size()) {}

void InputState::clear()
{
    pressed.clear();
    std::fill(counts.begin(), counts.end(), 0);
    std::fill(analog.begin(), analog.end(), 0);
}

void InputState::press(int physical, int action, int modifier, const ActionEvent &emit)
{
    if (action < 0 || !pressed.emplace(physical, Press{action, modifier}).second) return;
    if (++counts[action] == 1) emit(bindings.actions[action].command, true);
}

void InputState::release(int physical, const ActionEvent &emit)
{
    const auto it = pressed.find(physical);
    if (it == pressed.end()) return;
    const int action = it->second.action;
    pressed.erase(it);
    if (--counts[action] == 0) emit(bindings.actions[action].command, false);
}

void InputState::key(SDL_Keysym key, bool down, const ActionEvent &emit)
{
    if (key.scancode == SDL_SCANCODE_UNKNOWN) key.scancode = SDL_GetScancodeFromKey(key.sym);
    if (key.scancode == SDL_SCANCODE_UNKNOWN) return;
    if (!down) {
        release(key.scancode, emit);
        // Release chords when the modifier is lifted before their other key.
        for (auto it = pressed.begin(); it != pressed.end();) {
            const auto [physical, active] = *it++;
            if (!hasModifiers(key.mod, active.modifier)) release(physical, emit);
        }
        return;
    }
    int action = -1, modifier = 0;
    for (size_t i = 0; i < bindings.keys.size(); ++i) {
        for (const auto &binding : bindings.keys[i]) {
            const int required = match(binding, key);
            if (required >= 0 && (action < 0 || (required && !modifier))) {
                action = static_cast<int>(i);
                modifier = required;
            }
        }
    }
    press(key.scancode, action, modifier, emit);
}

void InputState::pointer(std::string_view name, int physical, bool down, const ActionEvent &emit)
{
    if (!down) { release(physical, emit); return; }
    for (size_t i = 0; i < bindings.keys.size(); ++i)
        for (const auto &binding : bindings.keys[i])
            if (binding.input == name && binding.modifier.empty()) {
                press(physical, static_cast<int>(i), 0, emit);
                return;
            }
}

void InputState::mouse(Uint8 button, bool down, const ActionEvent &emit)
{
    for (const auto &input : g_aSdlMouseInputs)
        if (button && input.button == button) {
            pointer(input.name, SDL_NUM_SCANCODES + button, down, emit);
            return;
        }
}

void InputState::wheel(int direction, const ActionEvent &emit)
{
    if (!direction) return;
    constexpr int physical = SDL_NUM_SCANCODES + 256;
    pointer(direction > 0 ? "wheel-up" : "wheel-down", physical, true, emit);
    release(physical, emit);
}

void InputState::controller(const PadSnapshot &snapshot, const ActionEvent &emit, bool active)
{
    std::fill(analog.begin(), analog.end(), 0);
    static const Calibration defaults;
    const auto stored = bindings.calibration.find(snapshot.guid);
    for (int i = 0; i < SDL_PAD_CONTROLS; ++i) {
        const int physical = SDL_NUM_SCANCODES + 257 + i;
        const int code = bindings.pad[i];
        if (active && snapshot.held[i]) {
            if (!lastButtons[i] && code >= 0) press(physical, code, 0, emit);
        } else release(physical, emit);
        if (!active || !snapshot.connected || code > -10) continue;
        const int axis = i - (snapshot.mapped ? SDL_PAD_LEFT_STICK_X : SDL_PAD_STICK_AXIS);
        if (axis < 0 || axis >= (snapshot.mapped ? 4 : std::min(SDL_PAD_STICK_AXES, snapshot.axes))) continue;
        const auto &calibration = axis < 2 && stored != bindings.calibration.end() ? stored->second : defaults;
        const float value = calibration.normalize(axis % 2, snapshot.axisValues[axis], bindings.deadZone);
        const int target = -10 - code;
        if (std::abs(value) > std::abs(analog[target / 2])) analog[target / 2] = target % 2 ? -value : value;
    }
    lastButtons = snapshot.held;
}

bool InputState::held(int command) const
{
    for (size_t i = 0; i < counts.size(); ++i)
        if (bindings.actions[i].command == command && counts[i]) return true;
    return false;
}

float InputState::axis(size_t index) const { return analog.at(index); }
} // namespace sdl2re
