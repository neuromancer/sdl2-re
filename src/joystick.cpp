#include "sdl2-re/joystick.h"

#include <algorithm>
#include <cmath>

namespace sdl2re {

static std::string guidString(SDL_JoystickGUID id)
{
    char text[33];
    SDL_JoystickGetGUIDString(id, text, sizeof(text));
    return text;
}

std::vector<JoystickInfo> listJoysticks()
{
    std::vector<JoystickInfo> devices;
    SDL_JoystickUpdate();
    {
        struct JoystickLock {
            JoystickLock() { SDL_LockJoysticks(); }
            ~JoystickLock() { SDL_UnlockJoysticks(); }
        } lock;
        const int count = SDL_NumJoysticks();
        for (int index = 0; index < count; ++index) {
            const auto instance = SDL_JoystickGetDeviceInstanceID(index);
            if (instance < 0)
                continue;
            const char *name = SDL_JoystickNameForIndex(index);
            const char *path = nullptr;
#if SDL_VERSION_ATLEAST(2, 24, 0)
            path = SDL_JoystickPathForIndex(index);
#endif
            devices.push_back({index, instance, name ? name : "", guidString(SDL_JoystickGetDeviceGUID(index)),
                               path ? path : "", false});
        }
    }
    for (auto &device : devices) {
        device.uniqueGuid = std::count_if(devices.begin(), devices.end(), [&](const JoystickInfo &other) {
            return device.guid == other.guid;
        }) == 1;
    }
    return devices;
}

JoystickReader::JoystickReader()
{
    slots.devices = devices.data();
    slots.count = static_cast<int>(devices.size());
    selection.instanceId = -1;
    slots.context = this;
    slots.changed = [](void *context, int slot, int index) {
        auto &reader = *static_cast<JoystickReader *>(context);
        const auto &device = reader.devices[slot];
        reader.descriptions[slot] = index >= 0 && !device.controller
            ? describe_joystick(index, SDL_JoystickNumAxes(device.joystick)) : JoystickDescription{};
    };
}

JoystickReader::~JoystickReader()
{
    stop();
}

bool JoystickReader::start()
{
    if (active)
        return true;
    // The game also declares its own main; without this, SDL refuses to start.
    SDL_SetMainReady();
    if (SDL_InitSubSystem(SDL_INIT_JOYSTICK | SDL_INIT_GAMECONTROLLER) != 0)
        return false;
    active = true;
    update();
    return true;
}

void JoystickReader::stop()
{
    if (!active)
        return;
    closeDevices();
    SDL_QuitSubSystem(SDL_INIT_GAMECONTROLLER | SDL_INIT_JOYSTICK);
    active = false;
}

void JoystickReader::closeDevices()
{
    for (int slot = 0; slot < slots.count; ++slot)
        SdlCloseJoystickSlot(&slots, slot);
}

void JoystickReader::prefer(SDL_JoystickID instance)
{
    if (selection.instanceId != instance) {
        closeDevices();
        selection.instanceId = instance;
    }
}

void JoystickReader::use_raw(bool enabled)
{
    SdlSetJoystickRaw(&slots, enabled);
}

void JoystickReader::update()
{
    if (!active)
        return;
    SDL_JoystickUpdate();
    SdlRefreshJoystickSlots(&slots, &selection, selection.instanceId >= 0 ? 1 : slots.count);
}

std::array<std::string, 2> JoystickReader::names() const
{
    std::array<std::string, 2> names;
    for (size_t slot = 0; slot < devices.size(); ++slot) {
        const auto &device = devices[slot];
        if (device.joystick == nullptr)
            continue;
        const char *name = device.controller != nullptr ? SDL_GameControllerName(device.controller)
                                                        : SDL_JoystickName(device.joystick);
        names[slot] = name != nullptr && *name != '\0' ? name : "?";
    }
    return names;
}

JoystickPosition JoystickReader::read(int slot) const
{
    JoystickPosition position;
    if (slot < 0 || static_cast<size_t>(slot) >= devices.size() || devices[slot].joystick == nullptr)
        return position;
    const auto &device = devices[slot];
    position.connected = true;
    position.x = SdlReadJoystickAxis(&device, 0) + 32768;
    position.y = SdlReadJoystickAxis(&device, 1) + 32768;
    for (int button = 0; button < SDL_JoystickNumButtons(device.joystick); ++button)
        position.button = position.button || SDL_JoystickGetButton(device.joystick, button) != 0;
    return position;
}

PadSnapshot JoystickReader::snapshot(int slot, int source) const
{
    PadSnapshot snapshot;

    if (slot < 0 || static_cast<size_t>(slot) >= devices.size() || devices[slot].joystick == nullptr)
        return snapshot;
    const auto &device = devices[slot];
    snapshot.connected = true;
    snapshot.mapped = device.controller != nullptr;
    snapshot.name = names()[slot];
    snapshot.guid = guidString(SDL_JoystickGetGUID(device.joystick));
    snapshot.buttons = SDL_JoystickNumButtons(device.joystick);
    snapshot.hats = SDL_JoystickNumHats(device.joystick);
    snapshot.axes = SDL_JoystickNumAxes(device.joystick);
    const SDL_JoystickType type = SDL_JoystickGetType(device.joystick);
    snapshot.joystick = descriptions[slot].joystick || type == SDL_JOYSTICK_TYPE_FLIGHT_STICK ||
                        type == SDL_JOYSTICK_TYPE_THROTTLE;
    snapshot.axisKinds = descriptions[slot].axes;
    if (snapshot.mapped) {
        for (int control = 0; control < SDL_PAD_BUTTONS; ++control)
            snapshot.held[control] = SdlJoystickControlHeld(&device, control, source);
        for (int axis = 0; axis < 4; ++axis) {
            const int value = SdlReadJoystickAxis(&device, axis);
            snapshot.axisValues[axis] = value / (value < 0 ? 32768.0f : 32767.0f);
            snapshot.held[SDL_PAD_LEFT_STICK_X + axis] = std::abs(value) >= 16384;
        }
        return snapshot;
    }
    for (int control = SDL_PAD_STICK_BUTTON; control < SDL_PAD_STICK_AXIS; ++control)
        snapshot.held[control] = SdlJoystickControlHeld(&device, control, source);
    for (int axis = 0; axis < std::min(snapshot.axes, SDL_PAD_STICK_AXES); ++axis)
        snapshot.axisValues[axis] =
            std::clamp(SDL_JoystickGetAxis(device.joystick, axis) / 32767.0f, -1.0f, 1.0f);
    return snapshot;
}

} // namespace sdl2re
