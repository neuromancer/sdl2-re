#pragma once

#include "bindings.h"

namespace sdl2re {
struct LaunchFlag { std::string id, label; bool defaultValue = false; };

struct LauncherArtwork {
    uint32_t width = 0, height = 0;
    std::vector<SDL_Color> pixels; // RGBA, row by row from the top left.
};
using ArtworkLoader = std::function<LauncherArtwork(const std::filesystem::path &)>;

struct LauncherInstallation {
    std::filesystem::path directory;
    std::string edition;
};
// An empty root requests automatic discovery. Return absolute data directories or an empty list.
using InstallationFinder = std::function<std::vector<LauncherInstallation>(const std::filesystem::path &)>;

// The first device is the default for new profiles or an unrecognized saved ID.
struct LauncherSoundDevice { std::string_view id, label; };

// Edits a copy and commits it atomically on Start. A validation error keeps
// the launcher open so the player can choose another installation.
bool runLauncher(const std::string &title, Bindings &bindings, const std::filesystem::path &file,
                 std::span<const LaunchFlag> flags,
                 const std::function<void(const std::filesystem::path &)> &validateDirectory,
                 const ArtworkLoader &loadArtwork = {}, const InstallationFinder &findInstallations = {},
                 std::span<const LauncherSoundDevice> soundDevices = {});
}
