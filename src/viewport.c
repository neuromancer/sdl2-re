#include "sdl2-re/viewport.h"

#include <limits.h>

SDL_Rect SdlFitViewport(int width, int height, int aspectWidth, int aspectHeight)
{
    SDL_Rect rect = {0, 0, 0, 0};
    if (width <= 0 || height <= 0 || aspectWidth <= 0 || aspectHeight <= 0)
        return rect;
    if ((Sint64)width * aspectHeight > (Sint64)height * aspectWidth) {
        rect.w = (int)((Sint64)height * aspectWidth / aspectHeight);
        rect.h = height;
    } else {
        rect.w = width;
        rect.h = (int)((Sint64)width * aspectHeight / aspectWidth);
    }
    rect.w = SDL_max(rect.w, 1);
    rect.h = SDL_max(rect.h, 1);
    rect.x = (width - rect.w) / 2;
    rect.y = height - rect.h - (height - rect.h) / 2;
    return rect;
}

static int WindowViewport(const SdlDisplayGeometry *geometry, SDL_Window *window, SDL_Rect *rect)
{
    int width, height;
    if (window == NULL || geometry == NULL || geometry->width <= 0 || geometry->height <= 0)
        return 0;
    SDL_GetWindowSize(window, &width, &height);
    *rect = SdlFitViewport(width, height, geometry->aspectWidth, geometry->aspectHeight);
    return rect->w > 0;
}

static int ScaleCoordinate(Sint64 coordinate, int from, int to, int origin)
{
    Sint64 numerator = coordinate * to;
    Sint64 rounded = (numerator + (numerator < 0 ? -from / 2 : from / 2)) / from;
    return (int)SDL_clamp(origin + rounded, INT_MIN, INT_MAX);
}

int SdlLogicalToWindow(const SdlDisplayGeometry *geometry, SDL_Window *window,
                       int x, int y, int *windowX, int *windowY)
{
    SDL_Rect rect;
    if (windowX == NULL || windowY == NULL || !WindowViewport(geometry, window, &rect))
        return 0;
    *windowX = ScaleCoordinate(x, geometry->width, rect.w, rect.x);
    *windowY = ScaleCoordinate(y, geometry->height, rect.h, rect.y);
    return 1;
}

int SdlWindowToLogical(const SdlDisplayGeometry *geometry, SDL_Window *window,
                       int x, int y, int *logicalX, int *logicalY)
{
    SDL_Rect rect;
    if (logicalX == NULL || logicalY == NULL || !WindowViewport(geometry, window, &rect))
        return 0;
    *logicalX = ScaleCoordinate((Sint64)x - rect.x, rect.w, geometry->width, 0);
    *logicalY = ScaleCoordinate((Sint64)y - rect.y, rect.h, geometry->height, 0);
    return 1;
}
