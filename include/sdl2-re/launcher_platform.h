#ifndef SDL2_RE_LAUNCHER_PLATFORM_H
#define SDL2_RE_LAUNCHER_PLATFORM_H

#include <filesystem>
#include <string>

namespace sdl2re {

// Call before creating the window. Returns true when it should be fullscreen.
bool fitLauncherToGamescope(int width, int height);

enum class FolderStatus { Selected, Cancelled, InitFailed, Failed };
struct FolderSelection {
    FolderStatus status;
    std::filesystem::path directory;
    std::string error;
};

class FolderPicker {
public:
    FolderPicker() = default;
    FolderPicker(const FolderPicker &) = delete;
    FolderPicker &operator=(const FolderPicker &) = delete;
    ~FolderPicker();

    // Open from a window callback so Cocoa has the application's activation policy.
    FolderSelection pick(const std::filesystem::path &currentDirectory);

private:
    bool initialized = false;
};

} // namespace sdl2re
#endif
