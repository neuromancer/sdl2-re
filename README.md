# sdl2-re

Reusable SDL2 platform code and Slint launcher components for native game ports.
The host supplies the game data, actions, settings, display geometry and mixer.
[Source and artwork credits](NOTICE.md)

## Integration

Add this repository as a submodule and call `add_subdirectory(sdl2-re)`.

| Target | Provides |
| --- | --- |
| `sdl2-re-platform` | C APIs for joystick slots and hotplug selection, symbolic keyboard and mouse inputs, audio output, and manual/auto-reset events. |
| `sdl2-re-graphics` | OpenGL function loading and shader helpers, aspect-correct window coordinates, screenshot directories and PNG output. |
| `sdl2-re-input` | C++ input profiles, action dispatch, joystick snapshots and platform axis descriptions. Links `sdl2-re-platform`. |
| `sdl2-re-launcher` | A ready-made Slint launcher, installation picker and binding editor. |
| `sdl2-re-mt32` | Optional MT-32 and CM-32L ROM detection and synthesis using Munt. |

For a custom launcher window, call `sdl2_re_target_launcher(your_target your_window.slint)`.
Import the editor from `@sdl2-re/controls.slint` and the calibration view from
`@sdl2-re/calibration.slint`. The editor accepts action rows, axis labels, optional
button and trigger choices, and read-only presets. The host can supply labels,
tooltips and footer text in its own translation domain.

Set `SDL2_RE_LAUNCHER=OFF` for builds without a GUI. The C++ input and launcher
targets use C++20. GUI builds require Rust 1.92 or newer and use pinned Slint
1.18.1 and Native File Dialog Extended 1.3.0. On Linux the launcher uses
Fontconfig and the desktop portal.

1. Construct `sdl2re::Bindings` with stable action and axis IDs. Each action supplies the integer command the game receives, its display label and its default keys. Bind physical positions with `scan-W`, characters with `w`, and mouse inputs with names such as `mouse-left` and `wheel-up`.
2. Load the profile from the path returned by `preferenceFile(organization, application)`. Pass it to `runLauncher` with launch flags and a directory-validation callback. Each flag can supply a default for profiles without a saved value. An optional artwork callback receives the current directory, including an empty path for auto-detection. Return RGBA pixels to display above the tabs or an empty `LauncherArtwork` to hide the image. Start validates the directory and saves preferences. Cancel discards the edits.
3. Feed keyboard, button and wheel events to `InputState`. Its callback receives press and release transitions. Use `held(command)` for movement and `axis(index)` for analog travel. Clear the state on focus loss. `JoystickReader` supplies live snapshots for mapped controllers and raw joysticks on the three desktop platforms.

For an installation picker, pass an `InstallationFinder` to `runLauncher`. Return validated data directories and their edition labels. An empty root requests the default search. **Add path…** passes the chosen folder and can add several installations at once. The picker merges aliases and restores the last valid selection. **Start game** also saves manually added installations, which the launcher checks again the next time it opens.

The file stores changed bindings by action ID. An empty binding stays unbound, and new actions pick up their defaults. Joystick calibration is stored per device GUID.

Enable `SDL2_RE_MT32` and link `sdl2-re-mt32` to use Roland music. The built-in launcher then offers AdLib and Roland MT-32. `Mt32Roms::scan` identifies matching control and PCM images, including split dumps. The launcher saves the choice in `flags["mt32"]` and the folder in `mt32Roms`.

Pass the game's supported `LauncherSoundDevice` entries to `runLauncher` for a separate **Sound** selector. The first entry is the default. **Start game** saves the selected ID in `Bindings::soundDevice`.

## Build scripts

Run `packaging/build-sdl2.sh PREFIX` to build the pinned native SDL2 runtime for a macOS or MSYS2 package. Run `packaging/build-launcher.sh BUILD_DIR TARGET` from the game's CMake project. It accepts additional CMake arguments, defaults to a release build, uses Ninja when available, and selects the matching Rust and C++ toolchains in MSYS2 CLANG64. Set `SDL2_RE_LAUNCHER_SOURCE` to configure another source directory and `CMAKE_BUILD_TYPE` to choose a build profile. `packaging/verify-sdl2.sh STAGED_DIRECTORY` checks the packaged SDL2 runtime.

To check the library independently, configure its source directory with CMake, build, and run `ctest --test-dir BUILD_DIR --output-on-failure`. See OpenTRArena’s Rampage controls for a complete consumer. [Rampage integration](https://github.com/neuromancer/OpenTRArena/tree/main/OpenTESArena/src/Rampage)
