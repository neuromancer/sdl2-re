#pragma once

#include "bindings.h"

namespace sdl2re {
struct LaunchFlag { std::string id, label; };

// Edits a copy and commits it atomically on Start. A validation error keeps
// the launcher open so the player can choose another installation.
bool runLauncher(const std::string &title, Bindings &bindings, const std::filesystem::path &file,
                 std::span<const LaunchFlag> flags,
                 const std::function<void(const std::filesystem::path &)> &validateDirectory);
}
