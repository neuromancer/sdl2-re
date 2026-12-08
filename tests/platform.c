#define SDL_MAIN_HANDLED
#include "sdl2-re/audio.h"
#include "sdl2-re/png.h"
#include "sdl2-re/sync.h"
#include "sdl2-re/viewport.h"

#include <stdio.h>

static int CheckEvents(void)
{
    SdlSyncEvent *manual = SdlCreateSyncEvent(1, 0);
    SdlSyncEvent *one = SdlCreateSyncEvent(0, 1);
    int ok = manual && one;
    if (ok) {
        SdlSignalSyncEvent(manual);
        ok = SdlWaitSyncEvent(manual, 0) == 0 && SdlWaitSyncEvent(manual, 0) == 0;
        SdlResetSyncEvent(manual);
        ok = ok && SdlWaitSyncEvent(manual, 1) == SDL_MUTEX_TIMEDOUT &&
             SdlWaitSyncEvent(one, 0) == 0 && SdlWaitSyncEvent(one, 0) == SDL_MUTEX_TIMEDOUT;
    }
    SdlDestroySyncEvent(one);
    SdlDestroySyncEvent(manual);
    return ok;
}

static int CheckCoordinates(void)
{
    const SdlDisplayGeometry geometry = {100, 100, 2, 1};
    SDL_Rect rect = SdlFitViewport(240, 151, 2, 1);
    SDL_Window *window = SDL_CreateWindow("viewport", 0, 0, 240, 151, SDL_WINDOW_HIDDEN);
    int x, y;
    int ok = rect.x == 0 && rect.y == 16 && rect.w == 240 && rect.h == 120 &&
             SdlLogicalToWindow(&geometry, window, 50, 50, &x, &y) && x == 120 && y == 76 &&
             SdlWindowToLogical(&geometry, window, x, y, &x, &y) && x == 50 && y == 50 &&
             SdlWindowToLogical(&geometry, window, 0, 4, &x, &y) && y == -10;
    SDL_DestroyWindow(window);
    return ok;
}

static int CheckPngRows(void)
{
    const unsigned char pixels[] = {255, 0, 0, 0, 0, 0, 255, 0};
    const unsigned char reversed[] = {0, 0, 255, 0, 255, 0, 0, 0};
    char forwardPath[80], reversePath[80];
    void *forward, *reverse;
    size_t forwardSize, reverseSize;
    Uint64 id = SDL_GetPerformanceCounter();
    SDL_snprintf(forwardPath, sizeof(forwardPath), "top-%" SDL_PRIu64 ".png", id);
    SDL_snprintf(reversePath, sizeof(reversePath), "bottom-%" SDL_PRIu64 ".png", id);
    int ok = SdlWritePng(forwardPath, pixels, 1, 2, 3, 4) &&
             SdlWritePng(reversePath, reversed + 4, 1, 2, 3, -4);
    forward = SDL_LoadFile(forwardPath, &forwardSize);
    reverse = SDL_LoadFile(reversePath, &reverseSize);
    ok = ok && forward && reverse && forwardSize > 8 && forwardSize == reverseSize &&
         SDL_memcmp(forward, reverse, forwardSize) == 0;
    SDL_free(forward);
    SDL_free(reverse);
    remove(forwardPath);
    remove(reversePath);
    return ok;
}

int main(void)
{
    SDL_AudioSpec desired;
    SDL_AudioDeviceID device;
    SDL_SetMainReady();
    SDL_setenv("SDL_VIDEODRIVER", "dummy", 1);
    SDL_setenv("SDL_AUDIODRIVER", "dummy", 1);
    if (SDL_Init(SDL_INIT_VIDEO) != 0 || !CheckEvents() || !CheckCoordinates() || !CheckPngRows())
        return 1;
    SDL_zero(desired);
    desired.freq = 44100;
    desired.format = AUDIO_S16SYS;
    desired.channels = 2;
    desired.samples = 1024;
    device = SdlOpenAudioOutput(&desired);
    if (!device)
        return 1;
    SdlCloseAudioOutput(device);
    if (SDL_WasInit(SDL_INIT_AUDIO))
        return 1;
    SDL_Quit();
    return 0;
}
