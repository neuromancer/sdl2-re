#ifndef SDL2_RE_SYNC_H
#define SDL2_RE_SYNC_H

#include <SDL.h>

#ifdef __cplusplus
extern "C" {
#endif

/* A manual-reset event wakes every waiter until reset. An auto-reset event
 * stays signaled until a single waiter consumes the signal. */
typedef struct SdlSyncEvent SdlSyncEvent;
SdlSyncEvent *SdlCreateSyncEvent(int manualReset, int initiallySignaled);
void SdlDestroySyncEvent(SdlSyncEvent *event);
void SdlSignalSyncEvent(SdlSyncEvent *event);
void SdlResetSyncEvent(SdlSyncEvent *event);
/* SDL_MUTEX_MAXWAIT waits indefinitely. Returns 0 on success, SDL_MUTEX_TIMEDOUT
 * on timeout or a negative SDL error. */
int SdlWaitSyncEvent(SdlSyncEvent *event, Uint32 milliseconds);

#ifdef __cplusplus
}
#endif
#endif
