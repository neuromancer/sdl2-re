#define SDL_MAIN_HANDLED
#include "sdl2-re/bindings.h"
#include <iostream>
#include <stdexcept>

namespace {
void require(bool condition, const char *description)
{
    if (!condition) throw std::runtime_error(description);
}

void check(const std::filesystem::path &file)
{
    const sdl2re::Bindings defaults({
        {1, "walk", "Walk", {{"scan-W"}, {"up"}}},
        {2, "fire", "Fire", {{"ctrl"}, {"mouse-left"}}},
        {3, "use", "Use", {{"e"}}}},
        {{"turn", "Turn"}}, {{"a", "use"}, {"right-stick-x", "turn"}});
    auto bindings = defaults;
    require(bindings.assignKey(1, 0, {"w"}), "reassign physical movement key to fire");
    require(bindings.keys[0].size() == 1, "moved the overlapping physical default");
    require(bindings.assignKey(2, 1, {"w", "shift"}), "add modified key");
    require(bindings.assignPad(18, -11), "invert analog axis");
    require(!bindings.assignPad(18, 0) && !bindings.assignPad(0, -10), "reject incompatible control types");
    bindings.directory = std::filesystem::path(u8"Game disc 日本");
    bindings.mt32Roms = std::filesystem::path(u8"Roland ROMs 日本");
    bindings.flags["mt32"] = true;
    bindings.soundDevice = "off";
    bindings.addedInstallations = {bindings.directory, std::filesystem::path(u8"Other demo")};
    bindings.flags["wide"] = true;
    bindings.calibration["virtual"].low[0] = 100;
    bindings.save(file);
    auto loaded = defaults;
    loaded.load(file);
    require(bindings.keys == loaded.keys && bindings.pad == loaded.pad && loaded.directory == bindings.directory &&
        loaded.flags["wide"] && loaded.calibration.at("virtual").low[0] == 100, "round trip preferences");
    require(loaded.addedInstallations == bindings.addedInstallations, "round trip added installations");
    require(loaded.mt32Roms == bindings.mt32Roms, "round trip MT-32 ROM folder");
    require(loaded.flags.at("mt32") && loaded.soundDevice == "off", "Roland music with effects off");
    sdl2re::InputState state(loaded);
    std::vector<std::pair<int, bool>> events;
    auto emit = [&](int action, bool down) { events.emplace_back(action, down); };
    auto key = [&](SDL_Scancode code, Uint16 modifiers, bool down) {
        state.key({code, SDL_GetKeyFromScancode(code), modifiers, 0}, down, emit);
    };
    key(SDL_SCANCODE_W, 0, true);
    key(SDL_SCANCODE_W, 0, true);
    state.mouse(SDL_BUTTON_LEFT, true, emit);
    key(SDL_SCANCODE_W, 0, false);
    require(state.held(2) && !state.held(1) && events.size() == 1, "two sources share a held action");
    state.mouse(SDL_BUTTON_LEFT, false, emit);
    require(!state.held(2) && events.size() == 2, "last release ends the action");
    key(SDL_SCANCODE_W, KMOD_LSHIFT, true);
    require(state.held(3) && !state.held(2), "specific chord wins");
    key(SDL_SCANCODE_LSHIFT, 0, false);
    require(!state.held(3), "releasing modifier ends chord");
    sdl2re::PadSnapshot pad;
    pad.connected = pad.mapped = pad.held[0] = true;
    pad.axisValues[2] = 1.0f;
    state.controller(pad, emit);
    require(state.held(3) && state.axis(0) == -1.0f, "controller button and inverted stick");
    state.controller({}, emit);
    require(!state.held(3) && state.axis(0) == 0.0f, "disconnect releases controls");
    state.controller(pad, emit, false);
    state.controller(pad, emit);
    require(!state.held(3), "button held in a menu does not fire on entering play");
    state.controller({}, emit);
    loaded.resetKeys();
    loaded.resetPad();
    require(loaded.assignKey(2, 0, {"wheel-up"}), "assign wheel input");
    events.clear();
    state.wheel(1, emit);
    require(events == std::vector<std::pair<int,bool>>{{3,true},{3,false}}, "wheel sends a complete press");
    loaded.keys[2].clear();
    loaded.soundDevice = "digital";
    loaded.save(file);
    auto unbound = defaults;
    unbound.load(file);
    require(unbound.flags.at("mt32") && unbound.soundDevice == "digital", "change effects while keeping Roland music");
    require(unbound.keys[2].empty() && unbound.keys[0] == defaults.keys[0] && unbound.pad == defaults.pad,
        "empty binding and restored defaults survive replacement");
    key(SDL_SCANCODE_UP, 0, true);
    state.clear();
    require(!state.held(1), "focus loss clears held inputs");
    defaults.save(file);
    unbound.load(file);
    require(unbound.soundDevice.empty(), "profiles without a sound device use the game default");
}
}

int main()
{
    SDL_SetMainReady();
    SDL_setenv("SDL_VIDEODRIVER", "dummy", 1);
    if (SDL_Init(SDL_INIT_VIDEO) != 0) { std::cerr << SDL_GetError() << '\n'; return 1; }
    const auto dir = std::filesystem::temp_directory_path() / ("sdl2-re-test-" + std::to_string(SDL_GetPerformanceCounter()));
    int status = 0;
    try { check(dir / "controls.cfg"); }
    catch (const std::exception &error) { std::cerr << error.what() << '\n'; status = 1; }
    std::filesystem::remove_all(dir);
    SDL_Quit();
    return status;
}
