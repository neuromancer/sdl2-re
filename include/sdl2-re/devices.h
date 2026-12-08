/* SDL joystick slots shared by the input reader and C game ports. */
#ifndef SDL2_RE_DEVICES_H
#define SDL2_RE_DEVICES_H

#include <SDL.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct SdlJoystickDevice {
    SDL_GameController *controller;
    SDL_Joystick *joystick;
    SDL_JoystickID instanceId;
} SdlJoystickDevice;

typedef struct SdlJoystickSlots {
    SdlJoystickDevice *devices; /* caller-owned, initially zeroed */
    int count;
    /* Called after opening a device, and before closing it (index -1). */
    void (*changed)(void *context, int slot, int deviceIndex);
    void *context;
    int raw;
} SdlJoystickSlots;

typedef struct SdlJoystickSelection {
    SDL_JoystickID instanceId; /* -1 for automatic */
    SDL_JoystickGUID guid;
    const char *path;
    int uniqueGuid;
} SdlJoystickSelection;

int SdlJoystickPreference(int deviceIndex);
int SdlFindJoystickSlot(const SdlJoystickSlots *slots, SDL_JoystickID instanceId);
void SdlCloseJoystickSlot(SdlJoystickSlots *slots, int slot);
/* Changing mode closes existing devices; the next refresh reopens them. */
int SdlSetJoystickRaw(SdlJoystickSlots *slots, int raw);
/* Fill free slots in preference order. Returns 1 when the selected device
 * reclaimed slot zero, updating its instance ID after reconnection. */
int SdlRefreshJoystickSlots(SdlJoystickSlots *slots, SdlJoystickSelection *selection,
                            int activeSlots);
Sint16 SdlReadJoystickAxis(const SdlJoystickDevice *device, int axis);
/* Buttons, hats, trigger presses and Steam paddles in pad_controls.h numbering. */
int SdlJoystickControlHeld(const SdlJoystickDevice *device, int control, int source);
int SdlControllerButtonControl(SDL_GameControllerButton button, int source);

#ifdef __cplusplus
}
#endif
#endif
