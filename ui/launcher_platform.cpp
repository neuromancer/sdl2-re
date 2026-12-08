#include "sdl2-re/launcher_platform.h"

#include <SDL.h>
#include <nfd.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>
#include <string_view>

namespace sdl2re {

bool fitLauncherToGamescope(int width, int height)
{
#ifdef __linux__
    const char *desktop = SDL_getenv("XDG_CURRENT_DESKTOP");
    if (!SDL_getenv("GAMESCOPE_WAYLAND_DISPLAY") && (!desktop || std::string_view(desktop) != "gamescope"))
        return false;
    if (width > 0 && height > 0 && !SDL_getenv("SLINT_SCALE_FACTOR") && SDL_InitSubSystem(SDL_INIT_VIDEO) == 0) {
        SDL_DisplayMode mode;
        if (SDL_GetDesktopDisplayMode(0, &mode) == 0 && mode.w > 0 && mode.h > 0) {
            const double scale = std::min(double(mode.w) / width, double(mode.h) / height);
            char text[16];
            std::snprintf(text, sizeof(text), "%.2f", std::floor(std::clamp(scale, 0.5, 4.0) * 20) / 20);
            SDL_setenv("SLINT_SCALE_FACTOR", text, 0);
        }
        SDL_QuitSubSystem(SDL_INIT_VIDEO);
    }
    return true;
#else
    (void)width;
    (void)height;
    return false;
#endif
}

FolderPicker::~FolderPicker()
{
    if (initialized)
        NFD_Quit();
}

FolderSelection FolderPicker::pick(const std::filesystem::path &currentDirectory)
{
    if (!initialized) {
        if (NFD_Init() != NFD_OKAY) {
            const char *detail = NFD_GetError();
            return {FolderStatus::InitFailed, {}, detail ? detail : ""};
        }
        initialized = true;
    }

    std::error_code error;
    std::string start;
    if (std::filesystem::is_directory(currentDirectory, error)) {
        const auto absolute = std::filesystem::absolute(currentDirectory, error);
        if (!error) {
            const auto utf8 = absolute.u8string();
            start.assign(utf8.begin(), utf8.end());
        }
    }

    nfdu8char_t *selected = nullptr;
    const auto result = NFD_PickFolderU8(&selected, start.empty() ? nullptr : start.c_str());
    if (result == NFD_CANCEL)
        return {FolderStatus::Cancelled, {}, {}};
    if (result != NFD_OKAY || !selected) {
        const char *detail = NFD_GetError();
        return {FolderStatus::Failed, {}, detail ? detail : ""};
    }
    std::unique_ptr<nfdu8char_t, decltype(&NFD_FreePathU8)> owned(selected, NFD_FreePathU8);
    const std::string_view utf8(owned.get());
    return {FolderStatus::Selected, std::u8string(utf8.begin(), utf8.end()), {}};
}

} // namespace sdl2re
