#ifndef SDL2_RE_JOYSTICK_H
#define SDL2_RE_JOYSTICK_H

#include "axes.h"
#include "devices.h"
#include "pad_controls.h"

#include <SDL.h>

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace sdl2re {

struct JoystickInfo {
    int index;
    SDL_JoystickID instanceId;
    std::string name, guid, path;
    bool uniqueGuid;
};

// Snapshot the current device list while SDL's joystick subsystem is running.
std::vector<JoystickInfo> listJoysticks();

struct JoystickPosition {
    bool connected = false;
    // Both axes are normalized to 0..65535.
    int x = 0;
    int y = 0;
    bool button = false;
};

// A joystick as the Joystick tab shows it: a mapped game controller's
// controls, or another joystick's buttons, hats and axes, numbered using
// the shared control numbers in pad_controls.h.
struct PadSnapshot {
    bool connected = false;
    // SDL maps it as a game controller.
    bool mapped = false;
    // It calls itself a joystick, or SDL knows it as a flight stick or a
    // throttle.
    bool joystick = false;
    std::string name;
    std::string guid;
    int buttons = 0;
    int hats = 0;
    int axes = 0;
    // What each axis is; empty when the platform does not say.
    std::vector<AxisKind> axisKinds;
    // Each control held now; a mapped controller's sticks count as held
    // past half their travel.
    std::array<bool, SDL_PAD_CONTROLS> held {};
    // The four mapped stick axes or the eight raw axes, normalized to -1..1.
    std::array<float, SDL_PAD_STICK_AXES> axisValues {};
};

// The first two SDL joysticks, shared by the game and the launcher.
class JoystickReader {
public:
    JoystickReader();
    JoystickReader(const JoystickReader &) = delete;
    JoystickReader &operator=(const JoystickReader &) = delete;
    ~JoystickReader();

    // Starts SDL's joystick support; on failure SDL_GetError() says why.
    bool start();
    void stop();
    // Put the chosen instance in the first slot; -1 restores both automatic slots.
    void prefer(SDL_JoystickID instance);
    // Read numbered inputs even when SDL also has a gamepad mapping.
    void use_raw(bool raw);
    // Reads the devices, opening new ones and closing those unplugged.
    void update();
    // Each slot's device name; empty for a free slot.
    std::array<std::string, 2> names() const;
    JoystickPosition read(int slot) const;
    // source is the preset's SdlPadSource, whose paddles mirror its controls.
    PadSnapshot snapshot(int slot, int source = SDL_PAD_SOURCE_AUTO) const;

private:
    void closeDevices();
    std::array<SdlJoystickDevice, 2> devices{};
    SdlJoystickSlots slots{};
    SdlJoystickSelection selection{};
    std::array<JoystickDescription, 2> descriptions{};
    bool active = false;
};

} // namespace sdl2re

#endif
