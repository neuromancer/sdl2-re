#pragma once

#include "joystick.h"

#include <filesystem>
#include <functional>
#include <map>
#include <span>
#include <string_view>

namespace sdl2re {

struct Binding {
    std::string input, modifier;
    bool operator==(const Binding &) const = default;
};

struct Action {
    int command; // Passed back to the game on press and release.
    std::string id, label;
    std::vector<Binding> defaults;
};

struct Axis {
    std::string id, label;
};

struct Calibration {
    std::array<int, 2> low{0, 0}, centre{32768, 32768}, high{65535, 65535};
    bool valid() const;
    float normalize(int axis, float value, int deadZone) const;
};

// Changes are stored by stable action and control names. Newly introduced
// actions inherit their defaults when loading an older game's profile.
class Bindings {
public:
    Bindings(std::vector<Action> actions, std::vector<Axis> axes,
             const std::map<std::string, std::string> &defaultPad);

    std::vector<Action> actions;
    std::vector<Axis> axes;
    std::vector<std::vector<Binding>> keys;
    std::array<int, SDL_PAD_CONTROLS> pad;
    int source = SDL_PAD_SOURCE_AUTO, slot = 0, deadZone = 22;
    std::map<std::string, Calibration> calibration; // SDL joystick GUID
    std::filesystem::path directory;
    std::vector<std::filesystem::path> addedInstallations;
    std::filesystem::path mt32Roms;
    std::string soundDevice;
    std::map<std::string, bool> flags;

    bool assignKey(size_t row, size_t slot, const Binding &binding);
    void resetKeys();
    void resetPad();
    void load(const std::filesystem::path &file);
    void save(const std::filesystem::path &file) const;
    bool assignPad(int control, int code);
    // The row index for buttons; -1 is unbound. Axes start at -10
    // and take two codes per axis, the second for inverted travel.
    int code(std::string_view id) const;

private:
    std::array<int, SDL_PAD_CONTROLS> defaultPad;
};

using ActionEvent = std::function<void(int command, bool down)>;

class InputState {
public:
    explicit InputState(const Bindings &bindings);
    void key(SDL_Keysym key, bool down, const ActionEvent &emit);
    void mouse(Uint8 button, bool down, const ActionEvent &emit);
    void wheel(int direction, const ActionEvent &emit);
    void controller(const PadSnapshot &snapshot, const ActionEvent &emit, bool active = true);
    bool held(int command) const;
    float axis(size_t index) const;
    void clear();

private:
    const Bindings &bindings;
    struct Press { int action, modifier; };
    std::map<int, Press> pressed;
    std::vector<int> counts;
    std::vector<float> analog;
    std::array<bool, SDL_PAD_CONTROLS> lastButtons{};
    void press(int physical, int action, int modifier, const ActionEvent &emit);
    void release(int physical, const ActionEvent &emit);
    void pointer(std::string_view name, int physical, bool down, const ActionEvent &emit);
};

std::filesystem::path preferenceFile(const char *organization, const char *application);
} // namespace sdl2re
