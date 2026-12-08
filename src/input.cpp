#include "sdl2-re/bindings.h"

#include "sdl2-re/keys.h"

#include <algorithm>

namespace sdl2re {
namespace {
SdlKeyBinding resolve(const Binding &binding)
{
    SdlKeyBinding result{};
    if (binding.input.starts_with("scan-")) {
        result.key = SDL_GetScancodeFromName(binding.input.c_str() + 5);
    } else {
        SdlResolveKeyName(binding.input.c_str(), &result);
        // SDL can supply names for physical keys even before a window exists.
        if (result.key == SDL_SCANCODE_UNKNOWN && binding.input.size() == 1)
            result.key = SDL_GetScancodeFromName(binding.input.c_str());
    }
    result.modifier |= SdlKeyModifierMask(binding.modifier.c_str());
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
    if (!binding.modifier.empty() && !SdlKeyModifierMask(binding.modifier.c_str())) return -1;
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
    if (const char *name = SdlMouseButtonName(button))
        pointer(name, SDL_NUM_SCANCODES + button, down, emit);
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
