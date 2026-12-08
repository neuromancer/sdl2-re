#define SDL_MAIN_HANDLED
#include "sdl2-re/joystick.h"
#include "sdl2-re/keys.h"

#include <algorithm>
#include <iostream>
#include <stdexcept>

namespace {

void require(bool condition, const char *description)
{
    if (!condition)
        throw std::runtime_error(description);
}

void checkDevices()
{
    const int stick = SDL_JoystickAttachVirtual(SDL_JOYSTICK_TYPE_FLIGHT_STICK, 3, 4, 1);
    const int pad = SDL_JoystickAttachVirtual(SDL_JOYSTICK_TYPE_GAMECONTROLLER, 6, 16, 1);
    require(stick >= 0 && pad >= 0, "attach virtual joysticks");
    const auto stickId = SDL_JoystickGetDeviceInstanceID(stick);
    const auto padId = SDL_JoystickGetDeviceInstanceID(pad);
    const auto list = sdl2re::listJoysticks();
    const auto found = std::find_if(list.begin(), list.end(), [=](const auto &entry) {
        return entry.instanceId == stickId;
    });
    require(found != list.end() && found->index == stick && !found->name.empty() &&
            found->guid.size() == 32 && found->uniqueGuid, "identify the joystick in the device list");

    sdl2re::JoystickReader reader;
    reader.prefer(stickId);
    reader.use_raw(true);
    require(reader.start(), "start the joystick reader");
    auto *device = SDL_JoystickFromInstanceID(stickId);
    require(device && !reader.read(1).connected, "select a specific joystick");
    require(SDL_JoystickSetVirtualAxis(device, 0, -32768) == 0 &&
            SDL_JoystickSetVirtualHat(device, 0, SDL_HAT_RIGHTUP) == 0 &&
            SDL_JoystickSetVirtualButton(device, 2, SDL_PRESSED) == 0, "set virtual inputs");
    reader.update();
    const auto raw = reader.snapshot(0);
    require(raw.connected && !raw.mapped && raw.axisValues[0] == -1.0f &&
            raw.held[SDL_PAD_STICK_BUTTON + 2] && raw.held[SDL_PAD_STICK_HAT] &&
            raw.held[SDL_PAD_STICK_HAT + 3], "raw axes, hats and buttons share the control table");
    require(reader.read(0).x == 0 && reader.read(0).button, "calibration position and button");

    reader.prefer(padId);
    reader.use_raw(false);
    reader.update();
    require(reader.snapshot(0).mapped, "open a mapped controller");
    reader.use_raw(true);
    reader.update();
    require(reader.snapshot(0).connected && !reader.snapshot(0).mapped, "reopen the same device raw");
    reader.stop();

    SdlJoystickDevice devices[2]{};
    SdlJoystickSlots slots{devices, 2, nullptr, nullptr};
    SdlJoystickSelection choice{stickId, SDL_JoystickGetDeviceGUID(stick), nullptr, true};
    SdlSetJoystickRaw(&slots, true);
    require(SdlRefreshJoystickSlots(&slots, &choice, 2) && devices[0].instanceId == stickId,
            "preferred joystick owns primary slot");
    require(SDL_JoystickDetachVirtual(stick) == 0, "unplug primary joystick");
    SdlRefreshJoystickSlots(&slots, &choice, 2);
    require(SdlFindJoystickSlot(&slots, stickId) == -1, "drop disconnected instance");
    const int replacement = SDL_JoystickAttachVirtual(SDL_JOYSTICK_TYPE_FLIGHT_STICK, 3, 4, 1);
    require(replacement >= 0, "reconnect virtual joystick");
    const auto newId = SDL_JoystickGetDeviceInstanceID(replacement);
    require(newId != stickId && SdlRefreshJoystickSlots(&slots, &choice, 2) &&
            choice.instanceId == newId && devices[0].instanceId == newId, "reclaim slot by unique GUID");
    SdlRefreshJoystickSlots(&slots, nullptr, 0);
    require(!devices[0].joystick && !devices[1].joystick, "close all slots");

    SdlKeyBinding binding{};
    require(SdlResolveKeyName("keypad-5", &binding) && binding.key == SDL_SCANCODE_KP_5,
            "resolve numbered keypad keys");
    require(SdlResolveKeyName("enter", &binding) && binding.otherKey == SDL_SCANCODE_KP_ENTER,
            "resolve either Enter");
    require(SdlResolveKeyName("wheel-down", &binding) && !binding.key && binding.wheel == -1,
            "resolving a pointer input clears the previous key");
    require(!SdlResolveKeyName("", &binding) && binding.wheel == 0, "an empty binding is unbound");
}

} // namespace

int main()
{
    SDL_SetMainReady();
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    if (SDL_Init(SDL_INIT_JOYSTICK | SDL_INIT_GAMECONTROLLER) != 0) {
        std::cerr << SDL_GetError() << '\n';
        return 1;
    }
    int status = 0;
    try {
        checkDevices();
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        status = 1;
    }
    SDL_Quit();
    return status;
}
