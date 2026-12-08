/* PNG output through SDL UTF-8 paths. */
#ifndef SDL2_RE_PNG_H
#define SDL2_RE_PNG_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Pixels start at the top row. Use a negative byte stride for bottom-up
 * buffers, or zero for packed rows. Accepts 1 to 4 channels, as in PNG. */
int SdlWritePng(const char *path, const unsigned char *pixels, int width,
                int height, int channels, ptrdiff_t stride);

#ifdef __cplusplus
}
#endif

#endif /* SDL2_RE_PNG_H */
