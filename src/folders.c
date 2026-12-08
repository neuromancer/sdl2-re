/* Platform screenshot directories. */
#include "sdl2-re/folders.h"

#include <SDL.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <wchar.h>
#include <windows.h>
#include <shlobj.h>
#else
#include <errno.h>
#include <stdio.h>
#include <sys/stat.h>
#endif

static int JoinPath(char *path, size_t size, const char *base, const char *separator,
                    const char *suffix)
{
    int length = SDL_snprintf(path, size, "%s%s%s", base, separator, suffix);
    if (length < 0 || (size_t)length >= size) {
        path[0] = 0;
        return 0;
    }
    return 1;
}

#if defined(_WIN32)

static void ScreenshotFolder(const char *subfolder, char *path, size_t size)
{
    wchar_t pictures[MAX_PATH];
    wchar_t *folder;
    char *pictures8;

    if (SHGetFolderPathW(0, CSIDL_MYPICTURES | CSIDL_FLAG_CREATE, 0,
                         SHGFP_TYPE_CURRENT, pictures) != S_OK)
        return;
    pictures8 = SDL_iconv_string("UTF-8", "UTF-16LE", (const char *)pictures,
                                 (wcslen(pictures) + 1) * sizeof(wchar_t));
    if (pictures8 == 0)
        return;
    JoinPath(path, size, pictures8, *subfolder ? "\\" : "", subfolder);
    SDL_free(pictures8);
    if (!path[0] || !*subfolder)
        return;
    folder = (wchar_t *)SDL_iconv_string("UTF-16LE", "UTF-8", path,
                                         strlen(path) + 1);
    if (folder == 0 || (!CreateDirectoryW(folder, 0) &&
                        GetLastError() != ERROR_ALREADY_EXISTS))
        path[0] = 0;
    SDL_free(folder);
}

#elif defined(__APPLE__)

static void ScreenshotFolder(const char *subfolder, char *path, size_t size)
{
    const char *home;

    (void)subfolder;
    home = getenv("HOME");
    if (home != 0 && home[0] != 0)
        JoinPath(path, size, home, "/", "Desktop");
}

#else

/* XDG_PICTURES_DIR from user-dirs.dirs, as xdg-user-dirs writes it:
 * "$HOME/Pictures" or an absolute path, in double quotes. */
static int GetXdgPicturesFolder(char *path, size_t size)
{
    const char *configHome;
    const char *home;
    char file[1024];
    char line[1024];
    char *value;
    char *end;
    FILE *dirs;
    int found;

    home = getenv("HOME");
    if (home == 0 || home[0] == 0)
        return 0;
    configHome = getenv("XDG_CONFIG_HOME");
    if (configHome != 0 && configHome[0] != 0) {
        if (!JoinPath(file, sizeof(file), configHome, "/", "user-dirs.dirs"))
            return 0;
    } else if (!JoinPath(file, sizeof(file), home, "/", ".config/user-dirs.dirs"))
        return 0;
    dirs = fopen(file, "r");
    if (dirs == 0)
        return 0;
    found = 0;
    while (!found && fgets(line, sizeof(line), dirs) != 0) {
        if (strncmp(line, "XDG_PICTURES_DIR=\"", 18) != 0)
            continue;
        value = line + 18;
        end = strchr(value, '"');
        if (end == 0)
            continue;
        *end = 0;
        if (strncmp(value, "$HOME/", 6) == 0 || strcmp(value, "$HOME") == 0)
            JoinPath(path, size, home, "", value + 5);
        else
            JoinPath(path, size, value, "", "");
        found = path[0] == '/';
    }
    fclose(dirs);
    return found;
}

static void ScreenshotFolder(const char *subfolder, char *path, size_t size)
{
    char pictures[1024];

    if (!GetXdgPicturesFolder(pictures, sizeof(pictures)))
        return;
    if (!JoinPath(path, size, pictures, *subfolder ? "/" : "", subfolder))
        return;
    if (mkdir(path, 0755) != 0 && errno != EEXIST)
        path[0] = 0;
}

#endif

void SdlGetScreenshotFolder(const char *subfolder, char *path, size_t size)
{
    if (path == NULL || size == 0)
        return;
    path[0] = 0;
    ScreenshotFolder(subfolder != NULL ? subfolder : "", path, size);
}
