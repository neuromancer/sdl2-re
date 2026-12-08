#ifndef SDL2_RE_AUDIO_H
#define SDL2_RE_AUDIO_H

#include <SDL.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Open playback with the supplied format and callback. Each successful open
 * owns one SDL audio subsystem reference until close. */
SDL_AudioDeviceID SdlOpenAudioOutput(const SDL_AudioSpec *desired);
void SdlCloseAudioOutput(SDL_AudioDeviceID device);

#ifdef __cplusplus
}
#endif
#endif
