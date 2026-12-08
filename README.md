# sdl2-re

Shared SDL2 input and Slint launcher for native game ports. The keyboard and mouse editor, gamepad and Steam controller diagrams, raw joystick view, calibration screen and native folder picker come from wc1-re. The host supplies its title, settings, actions, axes, default controls and game-directory validation. [Source and artwork credits](NOTICE.md)

## Integration

Add this repository as a submodule and call `add_subdirectory(sdl2-re)`. Link `sdl2-re-input` for SDL2 input or `sdl2-re-launcher` for input and the GUI. A C++20 compiler and SDL2 are required. GUI builds also require Rust 1.92 or newer and use pinned Slint 1.18.1 and Native File Dialog Extended 1.3.0. On Linux the launcher uses Fontconfig and the desktop portal. Set `SDL2_RE_LAUNCHER=OFF` for an input-only build.

1. Construct `sdl2re::Bindings` with stable action and axis IDs. Each action supplies the integer command the game receives, its display label and its default keys. Bind physical positions with `scan-W`, characters with `w`, and mouse inputs with names such as `mouse-left` and `wheel-up`.
2. Load the profile from the path returned by `preferenceFile(organization, application)`. Pass it to `runLauncher` with launch flags and a directory-validation callback. Each flag can supply a default for profiles without a saved value. An optional artwork callback receives the current directory, including an empty path for auto-detection. Return RGBA pixels to display above the tabs or an empty `LauncherArtwork` to hide the image. Start validates the directory and saves preferences. Cancel discards the edits.
3. Feed keyboard, button and wheel events to `InputState`. Its callback receives press and release transitions. Use `held(command)` for movement and `axis(index)` for analog travel. Clear the state on focus loss. `JoystickReader` supplies live snapshots for mapped controllers and raw joysticks on the three desktop platforms.

For an installation picker, pass an `InstallationFinder` as the last argument to `runLauncher`. Return validated data directories and their edition labels. An empty root requests the default search. **Add path…** passes the chosen folder and can add several installations at once. The picker merges aliases and restores the last valid selection. **Start game** also saves manually added installations, which the launcher checks again the next time it opens.

The file stores changed bindings by action ID. An empty binding stays unbound, and new actions pick up their defaults. Joystick calibration is stored per device GUID.

## Build scripts

Run `packaging/build-sdl2.sh PREFIX` to build the pinned native SDL2 runtime for a macOS or MSYS2 package. Run `packaging/build-launcher.sh BUILD_DIR TARGET` from the game's CMake project. It accepts additional CMake arguments, uses Ninja and the release profile, and selects the matching Rust and C++ toolchains in MSYS2 CLANG64. `packaging/verify-sdl2.sh STAGED_DIRECTORY` checks the packaged SDL2 runtime.

To check the library independently, configure its source directory with CMake, build, and run `ctest --test-dir BUILD_DIR --output-on-failure`. See OpenTRArena’s Rampage controls for a complete consumer. [Rampage integration](https://github.com/neuromancer/OpenTRArena/tree/main/OpenTESArena/src/Rampage)
