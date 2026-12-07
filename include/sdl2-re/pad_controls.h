/* Stable SDL controller and raw joystick control numbers used by the editor and game. */
#ifndef SDL2_RE_PAD_CONTROLS_H
#define SDL2_RE_PAD_CONTROLS_H

/* Custom's input source; Automatic keeps SDL's mapped/raw device choice.
 * Saved by number, so a new source goes last. */
enum SdlPadSource {
    SDL_PAD_SOURCE_AUTO,
    SDL_PAD_SOURCE_GAMEPAD,
    SDL_PAD_SOURCE_STEAM_DECK,
    SDL_PAD_SOURCE_JOYSTICK,
    SDL_PAD_SOURCE_STEAM_CONTROLLER
};

#define SDL_PAD_CONTROLS 68
/* The gamepad's controls. */
#define SDL_PAD_GAMEPAD_CONTROLS 20
#define SDL_PAD_BUTTONS 16
#define SDL_PAD_LEFT_TRIGGER 6
#define SDL_PAD_RIGHT_TRIGGER 7
#define SDL_PAD_DPAD_UP 12
#define SDL_PAD_LEFT_STICK_X 16
#define SDL_PAD_LEFT_STICK_Y 17
#define SDL_PAD_RIGHT_STICK_X 18
#define SDL_PAD_RIGHT_STICK_Y 19
/* Another joystick's: its buttons, its hats' directions (up, down, left and
 * right) and its axes. */
#define SDL_PAD_STICK_BUTTON 20
#define SDL_PAD_STICK_BUTTONS 32
#define SDL_PAD_STICK_HAT 52
#define SDL_PAD_STICK_HATS 2
#define SDL_PAD_STICK_AXIS 60
#define SDL_PAD_STICK_AXES 8

static const char *const g_apszSdlPadControls[SDL_PAD_CONTROLS] = {
    "a", "b", "x", "y", "left-shoulder", "right-shoulder", "left-trigger", "right-trigger",
    "back", "start", "left-stick-click", "right-stick-click",
    "dpad-up", "dpad-down", "dpad-left", "dpad-right",
    "left-stick-x", "left-stick-y", "right-stick-x", "right-stick-y",
    "button-1", "button-2", "button-3", "button-4", "button-5", "button-6", "button-7", "button-8",
    "button-9", "button-10", "button-11", "button-12", "button-13", "button-14", "button-15",
    "button-16", "button-17", "button-18", "button-19", "button-20", "button-21", "button-22",
    "button-23", "button-24", "button-25", "button-26", "button-27", "button-28", "button-29",
    "button-30", "button-31", "button-32",
    "hat-1-up", "hat-1-down", "hat-1-left", "hat-1-right",
    "hat-2-up", "hat-2-down", "hat-2-left", "hat-2-right",
    "axis-1", "axis-2", "axis-3", "axis-4", "axis-5", "axis-6", "axis-7", "axis-8"
};

/* SDL's Steam Deck driver numbers PADDLE1..4 as R4, L4, R5, L5. Rear
 * buttons mirror the D-pad, including its communications-menu behavior.
 * Steam Input can expose the same directions on its virtual controller. */
static inline int SdlSteamDeckPaddleControl(int paddle)
{
    static const int controls[4] = {14, 12, 15, 13};

    return paddle >= 0 && paddle < 4 ? controls[paddle] : -1;
}

/* The control a paddle mirrors. SDL numbers the Steam Controller's grips
 * PADDLE1 (right) and PADDLE2 (left); they mirror D-pad right and left. */
static inline int SdlPresetPaddleControl(int source, int paddle)
{
    static const int grips[2] = {15, 14};

    if (source == SDL_PAD_SOURCE_STEAM_CONTROLLER)
        return paddle >= 0 && paddle < 2 ? grips[paddle] : -1;
    return SdlSteamDeckPaddleControl(paddle);
}

#endif
