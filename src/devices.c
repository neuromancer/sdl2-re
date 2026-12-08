#include "sdl2-re/devices.h"
#include "sdl2-re/pad_controls.h"

#include <string.h>

int SdlJoystickPreference(int deviceIndex)
{
    switch (SDL_JoystickGetDeviceType(deviceIndex)) {
    case SDL_JOYSTICK_TYPE_GAMECONTROLLER:
    case SDL_JOYSTICK_TYPE_FLIGHT_STICK:
    case SDL_JOYSTICK_TYPE_ARCADE_STICK:
        return 0;
    case SDL_JOYSTICK_TYPE_UNKNOWN:
        return SDL_IsGameController(deviceIndex) ? 0 : 1;
    default:
        return 2;
    }
}

int SdlFindJoystickSlot(const SdlJoystickSlots *slots, SDL_JoystickID instanceId)
{
    int slot;
    for (slot = 0; slot < slots->count; slot++) {
        const SdlJoystickDevice *device = &slots->devices[slot];
        if (device->joystick != NULL && device->instanceId == instanceId)
            return slot;
    }
    return -1;
}

void SdlCloseJoystickSlot(SdlJoystickSlots *slots, int slot)
{
    SdlJoystickDevice *device;

    if (slot < 0 || slot >= slots->count)
        return;
    device = &slots->devices[slot];
    if (device->joystick == NULL)
        return;
    if (slots->changed != NULL)
        slots->changed(slots->context, slot, -1);
    if (device->controller != NULL)
        SDL_GameControllerClose(device->controller);
    else
        SDL_JoystickClose(device->joystick);
    SDL_zero(*device);
    device->instanceId = -1;
}

int SdlSetJoystickRaw(SdlJoystickSlots *slots, int raw)
{
    int slot;
    raw = raw != 0;
    if (slots->raw == raw)
        return 0;
    for (slot = 0; slot < slots->count; slot++)
        SdlCloseJoystickSlot(slots, slot);
    slots->raw = raw;
    return 1;
}

static void OpenJoystick(SdlJoystickSlots *slots, int slot, int index)
{
    SdlJoystickDevice *device = &slots->devices[slot];

    if (!slots->raw && SDL_IsGameController(index))
        device->controller = SDL_GameControllerOpen(index);
    if (device->controller != NULL) {
        device->joystick = SDL_GameControllerGetJoystick(device->controller);
        if (device->joystick == NULL) {
            SDL_GameControllerClose(device->controller);
            device->controller = NULL;
        }
    }
    if (device->joystick == NULL)
        device->joystick = SDL_JoystickOpen(index);
    if (device->joystick != NULL) {
        device->instanceId = SDL_JoystickInstanceID(device->joystick);
        if (slots->changed != NULL)
            slots->changed(slots->context, slot, index);
    }
}

static int SdlFindPreferredJoystick(const SdlJoystickSelection *selection, int deviceCount)
{
    SDL_JoystickGUID guid;
    const char *path;
    int deviceIndex;
    int candidate;
    int matches;

    if (selection == NULL || selection->instanceId < 0)
        return -1;
    /* An attached device keeps its instance ID even if other devices leave. */
    for (deviceIndex = 0; deviceIndex < deviceCount; deviceIndex++) {
        if (SDL_JoystickGetDeviceInstanceID(deviceIndex) ==
            selection->instanceId)
            return deviceIndex;
    }

    if (selection->path == NULL && !selection->uniqueGuid)
        return -1;
    candidate = -1;
    matches = 0;
    for (deviceIndex = 0; deviceIndex < deviceCount; deviceIndex++) {
        guid = SDL_JoystickGetDeviceGUID(deviceIndex);
        if (memcmp(&guid, &selection->guid, sizeof(guid)) != 0)
            continue;
        path = 0;
#if SDL_VERSION_ATLEAST(2, 24, 0)
        path = SDL_JoystickPathForIndex(deviceIndex);
#endif
        if (selection->path != 0 && path != 0 &&
            strcmp(path, selection->path) == 0)
            return deviceIndex;
        candidate = deviceIndex;
        matches++;
    }
    /* A GUID identifies a model, not an individual unit. Only use it alone
     * if that model was unique in the launcher and is still unambiguous. */
    return selection->uniqueGuid && matches == 1 ? candidate : -1;
}

int SdlRefreshJoystickSlots(SdlJoystickSlots *slots, SdlJoystickSelection *selection,
                            int activeSlots)
{
    int slot, preference, index, count, preferred, reclaimed = 0;

    SDL_LockJoysticks();
    activeSlots = SDL_clamp(activeSlots, 0, slots->count);
    for (slot = 0; slot < slots->count; slot++) {
        SDL_Joystick *joystick = slots->devices[slot].joystick;
        if (slot >= activeSlots || (joystick != NULL && !SDL_JoystickGetAttached(joystick)))
            SdlCloseJoystickSlot(slots, slot);
    }
    count = SDL_NumJoysticks();
    preferred = SdlFindPreferredJoystick(selection, count);
    if (activeSlots && preferred >= 0) {
        selection->instanceId = SDL_JoystickGetDeviceInstanceID(preferred);
        if (SdlFindJoystickSlot(slots, selection->instanceId) != 0) {
            for (slot = 0; slot < activeSlots; slot++)
                SdlCloseJoystickSlot(slots, slot);
            OpenJoystick(slots, 0, preferred);
            reclaimed = slots->devices[0].joystick != NULL;
        }
    }
    slot = 0;
    for (preference = 0; preference < 3 && slot < activeSlots; preference++) {
        for (index = 0; index < count; index++) {
            SDL_JoystickID instance;
            while (slot < activeSlots && slots->devices[slot].joystick != NULL)
                slot++;
            if (slot == activeSlots)
                break;
            if (SdlJoystickPreference(index) != preference)
                continue;
            instance = SDL_JoystickGetDeviceInstanceID(index);
            if (instance >= 0 && SdlFindJoystickSlot(slots, instance) < 0)
                OpenJoystick(slots, slot, index);
        }
    }
    SDL_UnlockJoysticks();
    return reclaimed;
}

Sint16 SdlReadJoystickAxis(const SdlJoystickDevice *device, int axis)
{
    static const SDL_GameControllerAxis sticks[] = {
        SDL_CONTROLLER_AXIS_LEFTX, SDL_CONTROLLER_AXIS_LEFTY,
        SDL_CONTROLLER_AXIS_RIGHTX, SDL_CONTROLLER_AXIS_RIGHTY
    };

    if (axis < 0 || device->joystick == NULL)
        return 0;
    if (device->controller != NULL) {
        if (axis >= (int)SDL_arraysize(sticks))
            return 0;
        return SDL_GameControllerGetAxis(device->controller, sticks[axis]);
    }
    return axis < SDL_JoystickNumAxes(device->joystick) ? SDL_JoystickGetAxis(device->joystick, axis) : 0;
}

static const SDL_GameControllerButton buttons[SDL_PAD_BUTTONS] = {
    SDL_CONTROLLER_BUTTON_A, SDL_CONTROLLER_BUTTON_B,
    SDL_CONTROLLER_BUTTON_X, SDL_CONTROLLER_BUTTON_Y,
    SDL_CONTROLLER_BUTTON_LEFTSHOULDER, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER,
    SDL_CONTROLLER_BUTTON_INVALID, SDL_CONTROLLER_BUTTON_INVALID,
    SDL_CONTROLLER_BUTTON_BACK, SDL_CONTROLLER_BUTTON_START,
    SDL_CONTROLLER_BUTTON_LEFTSTICK, SDL_CONTROLLER_BUTTON_RIGHTSTICK,
    SDL_CONTROLLER_BUTTON_DPAD_UP, SDL_CONTROLLER_BUTTON_DPAD_DOWN,
    SDL_CONTROLLER_BUTTON_DPAD_LEFT, SDL_CONTROLLER_BUTTON_DPAD_RIGHT
};

int SdlControllerButtonControl(SDL_GameControllerButton button, int source)
{
    int i;
    if ((source == SDL_PAD_SOURCE_STEAM_DECK || source == SDL_PAD_SOURCE_STEAM_CONTROLLER) &&
        button >= SDL_CONTROLLER_BUTTON_PADDLE1 && button <= SDL_CONTROLLER_BUTTON_PADDLE4)
        return SdlPresetPaddleControl(source, button - SDL_CONTROLLER_BUTTON_PADDLE1);
    for (i = 0; button != SDL_CONTROLLER_BUTTON_INVALID && i < SDL_PAD_BUTTONS; i++) {
        if (buttons[i] == button)
            return i;
    }
    return -1;
}

int SdlJoystickControlHeld(const SdlJoystickDevice *device, int control, int source)
{
    static const Uint8 hatDirections[4] = {
        SDL_HAT_UP, SDL_HAT_DOWN, SDL_HAT_LEFT, SDL_HAT_RIGHT
    };

    int index;

    if (device->joystick == 0 || control < 0 || control >= SDL_PAD_CONTROLS)
        return 0;
    if (device->controller != 0) {
        if (control >= SDL_PAD_BUTTONS)
            return 0;
        if (control == SDL_PAD_LEFT_TRIGGER || control == SDL_PAD_RIGHT_TRIGGER)
            return SDL_GameControllerGetAxis(device->controller, control == SDL_PAD_LEFT_TRIGGER ?
                SDL_CONTROLLER_AXIS_TRIGGERLEFT : SDL_CONTROLLER_AXIS_TRIGGERRIGHT) >= 16384;
        if ((source == SDL_PAD_SOURCE_STEAM_DECK || source == SDL_PAD_SOURCE_STEAM_CONTROLLER) &&
            control >= SDL_PAD_DPAD_UP) {
            for (index = 0; index < 4; index++) {
                if (SdlPresetPaddleControl(source, index) == control &&
                    SDL_GameControllerGetButton(device->controller,
                        (SDL_GameControllerButton)(SDL_CONTROLLER_BUTTON_PADDLE1 + index)))
                    return 1;
            }
        }
        return SDL_GameControllerGetButton(device->controller, buttons[control]) != 0;
    }
    if (control < SDL_PAD_STICK_BUTTON || control >= SDL_PAD_STICK_AXIS)
        return 0;
    if (control >= SDL_PAD_STICK_HAT) {
        index = (control - SDL_PAD_STICK_HAT) / 4;
        return index < SDL_JoystickNumHats(device->joystick) &&
            (SDL_JoystickGetHat(device->joystick, index) &
             hatDirections[(control - SDL_PAD_STICK_HAT) % 4]) != 0;
    }
    index = control - SDL_PAD_STICK_BUTTON;
    return index < SDL_JoystickNumButtons(device->joystick) &&
        SDL_JoystickGetButton(device->joystick, index) != 0;
}
