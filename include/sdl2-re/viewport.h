#ifndef SDL2_RE_VIEWPORT_H
#define SDL2_RE_VIEWPORT_H

#include <SDL.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Logical pixel dimensions and the aspect ratio at which to display them. */
typedef struct SdlDisplayGeometry {
    int width, height;
    int aspectWidth, aspectHeight;
} SdlDisplayGeometry;

/* A centered viewport in SDL (top-left) coordinates. Any odd spare pixel
 * goes above or to the right of the image. Invalid dimensions give an empty rect. */
SDL_Rect SdlFitViewport(int width, int height, int aspectWidth, int aspectHeight);
int SdlLogicalToWindow(const SdlDisplayGeometry *geometry, SDL_Window *window,
                       int x, int y, int *windowX, int *windowY);
int SdlWindowToLogical(const SdlDisplayGeometry *geometry, SDL_Window *window,
                       int x, int y, int *logicalX, int *logicalY);

#ifdef __cplusplus
}
#endif
#endif
