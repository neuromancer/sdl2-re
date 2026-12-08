/* Symbolic keyboard and mouse bindings, resolved on the current SDL layout. */
#ifndef SDL2_RE_KEYS_H
#define SDL2_RE_KEYS_H

#include <SDL.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct SdlKeyBinding {
    SDL_Scancode key;
    /* The other side of a modifier key, or the keypad Enter. */
    SDL_Scancode otherKey;
    Uint16 modifier;
    /* An SDL mouse button, or a wheel direction (1 up, -1 down). */
    Uint8 button;
    Sint8 wheel;
} SdlKeyBinding;

/* Fills a binding from a key or pointer name. A shifted symbol includes its modifier. */
int SdlResolveKeyName(const char *name, SdlKeyBinding *binding);
Uint16 SdlKeyModifierMask(const char *name);
const char *SdlMouseButtonName(Uint8 button);

#ifdef __cplusplus
}
#endif
#endif
