/* Platform screenshot directories. */
#ifndef SDL2_RE_FOLDERS_H
#define SDL2_RE_FOLDERS_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Use the desktop on macOS or the pictures directory elsewhere. A nonempty
 * subfolder is created under Pictures. Returns an empty path on failure. */
void SdlGetScreenshotFolder(const char *subfolder, char *path, size_t size);

#ifdef __cplusplus
}
#endif

#endif /* SDL2_RE_FOLDERS_H */
