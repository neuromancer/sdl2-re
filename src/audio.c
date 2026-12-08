#include "sdl2-re/audio.h"

SDL_AudioDeviceID SdlOpenAudioOutput(const SDL_AudioSpec *desired)
{
    SDL_AudioDeviceID device;
    if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0)
        return 0;
    device = SDL_OpenAudioDevice(NULL, 0, desired, NULL, 0);
    if (device != 0)
        SDL_PauseAudioDevice(device, 0);
    else
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
    return device;
}

void SdlCloseAudioOutput(SDL_AudioDeviceID device)
{
    if (device != 0) {
        SDL_CloseAudioDevice(device);
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
    }
}
