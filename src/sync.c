#include "sdl2-re/sync.h"

struct SdlSyncEvent {
    SDL_mutex *mutex;
    SDL_cond *condition;
    int manualReset;
    int signaled;
};

SdlSyncEvent *SdlCreateSyncEvent(int manualReset, int initiallySignaled)
{
    SdlSyncEvent *event = SDL_calloc(1, sizeof(*event));
    if (event != NULL) {
        event->manualReset = manualReset;
        event->signaled = initiallySignaled;
        event->mutex = SDL_CreateMutex();
        event->condition = SDL_CreateCond();
        if (event->mutex == NULL || event->condition == NULL) {
            SdlDestroySyncEvent(event);
            return NULL;
        }
    }
    return event;
}

void SdlDestroySyncEvent(SdlSyncEvent *event)
{
    if (event != NULL) {
        if (event->condition != NULL)
            SDL_DestroyCond(event->condition);
        if (event->mutex != NULL)
            SDL_DestroyMutex(event->mutex);
        SDL_free(event);
    }
}

void SdlSignalSyncEvent(SdlSyncEvent *event)
{
    SDL_LockMutex(event->mutex);
    event->signaled = 1;
    if (event->manualReset)
        SDL_CondBroadcast(event->condition);
    else
        SDL_CondSignal(event->condition);
    SDL_UnlockMutex(event->mutex);
}

void SdlResetSyncEvent(SdlSyncEvent *event)
{
    SDL_LockMutex(event->mutex);
    event->signaled = 0;
    SDL_UnlockMutex(event->mutex);
}

int SdlWaitSyncEvent(SdlSyncEvent *event, Uint32 milliseconds)
{
    Uint32 start = SDL_GetTicks();
    int result = 0;
    SDL_LockMutex(event->mutex);
    while (!event->signaled && result == 0) {
        if (milliseconds == SDL_MUTEX_MAXWAIT) {
            result = SDL_CondWait(event->condition, event->mutex);
        } else {
            Uint32 elapsed = SDL_GetTicks() - start;
            if (elapsed >= milliseconds)
                result = SDL_MUTEX_TIMEDOUT;
            else
                result = SDL_CondWaitTimeout(event->condition, event->mutex, milliseconds - elapsed);
        }
    }
    if (result == 0 && !event->manualReset)
        event->signaled = 0;
    SDL_UnlockMutex(event->mutex);
    return result;
}
