#include "sdl2-re/launcher.h"
#include "launcher.h"
#include <nfd.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace sdl2re {
namespace {
using String = slint::SharedString;
template<class T>
std::shared_ptr<slint::VectorModel<T>> model(std::vector<T> rows)
{
    return std::make_shared<slint::VectorModel<T>>(std::move(rows));
}

#ifdef __linux__
bool running_under_gamescope()
{
    const char *desktop = std::getenv("XDG_CURRENT_DESKTOP");

    return std::getenv("GAMESCOPE_WAYLAND_DISPLAY") != nullptr ||
           (desktop != nullptr && std::string_view(desktop) == "gamescope");
}

/* Fits the launcher to the output, as the Steam Deck's own scale is too
   large, unless SLINT_SCALE_FACTOR is set. */
void fit_scale_to_output()
{
    constexpr double pageWidth = 800.0;
    constexpr double pageHeight = 660.0;
    SDL_DisplayMode mode;

    if (std::getenv("SLINT_SCALE_FACTOR") != nullptr || SDL_InitSubSystem(SDL_INIT_VIDEO) != 0)
        return;
    if (SDL_GetDesktopDisplayMode(0, &mode) == 0 && mode.w > 0 && mode.h > 0) {
        const double scale = std::clamp(std::min(mode.w / pageWidth, mode.h / pageHeight), 0.5, 4.0);
        char text[16];

        std::snprintf(text, sizeof(text), "%.2f", std::floor(scale * 20.0) / 20.0);
        setenv("SLINT_SCALE_FACTOR", text, 0);
    }
    SDL_QuitSubSystem(SDL_INIT_VIDEO);
}
#endif

void showKeys(LauncherWindow &window, const Bindings &profile)
{
    std::vector<std::shared_ptr<slint::Model<InputBinding>>> table;
    for (const auto &row : profile.keys) {
        std::vector<InputBinding> entries;
        for (const auto &b : row) {
            std::vector<String> parts;
            if (!b.modifier.empty()) parts.emplace_back(b.modifier);
            parts.emplace_back(b.input.starts_with("scan-") ? b.input.substr(5) : b.input);
            entries.push_back({model(std::move(parts)), "+", "", false});
        }
        table.push_back(model(std::move(entries)));
    }
    window.set_bindings(model(std::move(table)));
}

std::filesystem::path fromString(const String &value)
{
    const std::string_view text(value);
    return std::u8string(text.begin(), text.end());
}

class ControllerView {
    LauncherWindow &window;
    Bindings &profile;
    JoystickReader reader;
    PadSnapshot last;
    JoystickPosition position;
    Calibration recording;
    std::array<std::string, 2> deviceNames;
    bool lastButton = false;
    bool active = false;
    int slot = -1, source = -1;
    slint::Timer timer;

    void record()
    {
        if (!position.connected) return;
        const std::array<int, 2> xy{position.x, position.y};
        switch (window.get_step()) {
        case CalibrationStep::UpperLeft:
            recording.low = xy;
            window.set_step(CalibrationStep::LowerRight);
            break;
        case CalibrationStep::LowerRight:
            recording.high = xy;
            window.set_step(CalibrationStep::Centre);
            break;
        case CalibrationStep::Centre:
            recording.centre = xy;
            if (recording.valid()) {
                profile.calibration[last.guid] = recording;
                window.set_message(CalibrationMessage::Saved);
            } else window.set_message(CalibrationMessage::Failed);
            window.set_step(CalibrationStep::Idle);
            break;
        default: break;
        }
    }

    void update()
    {
        if (!window.get_device_visible()) {
            if (active) { reader.stop(); active = false; last = {}; slot = -1; }
            return;
        }
        if (!active && !(active = reader.start())) {
            window.set_message(CalibrationMessage::Unavailable);
            window.set_error_message(SDL_GetError());
            return;
        }
        const int nextSource = window.get_source(), nextSlot = window.get_slot();
        reader.use_raw(nextSource == SDL_PAD_SOURCE_JOYSTICK);
        reader.update();
        SDL_FlushEvents(SDL_JOYAXISMOTION, SDL_FINGERDOWN - 1);
        auto now = reader.snapshot(nextSlot, nextSource);
        auto names = reader.names();
        const bool changed = nextSlot != slot || nextSource != source || now.guid != last.guid;
        if (names != deviceNames || changed) {
            deviceNames = names;
            window.set_devices(model<String>({String(names[0]), String(names[1])}));
        }
        if (changed) {
            window.set_step(CalibrationStep::Idle);
            window.set_message(CalibrationMessage::None);
            lastButton = reader.read(nextSlot).button;
            slot = nextSlot;
            source = nextSource;
        }
        if (changed || now.connected != last.connected) {
            window.set_device({now.connected, now.mapped, now.joystick, String(now.name), now.buttons, now.hats, now.axes});
            std::vector<int> kinds;
            for (auto kind : now.axisKinds) kinds.push_back(static_cast<int>(kind));
            window.set_kinds(model(std::move(kinds)));
        }
        if (changed || now.held != last.held) {
            window.set_held(model(std::vector<bool>(now.held.begin(), now.held.end())));
            if (!changed && !window.get_calibrating())
                for (int i = 0; i < SDL_PAD_CONTROLS; ++i)
                    if (now.held[i] && !last.held[i]) { window.invoke_pad_pressed(i); break; }
        }
        if (changed || now.axisValues != last.axisValues)
            window.set_values(model<float>({now.axisValues.begin(), now.axisValues.end()}));
        last = std::move(now);
        position = reader.read(slot);
        if (!window.get_calibrating()) { lastButton = position.button; return; }
        if (position.button && !lastButton) record();
        lastButton = position.button;
        const auto it = profile.calibration.find(last.guid);
        window.set_calibrated(it != profile.calibration.end());
        const Calibration c = it == profile.calibration.end() ? Calibration{} : it->second;
        const int zone = static_cast<int>(window.get_dead_zone());
        StickView view{};
        view.x = position.x; view.y = position.y;
        view.left = c.low[0]; view.top = c.low[1]; view.right = c.high[0]; view.bottom = c.high[1];
        view.centre_x = c.centre[0]; view.centre_y = c.centre[1];
        view.zone_left = view.centre_x - (view.centre_x - view.left) * zone / 100;
        view.zone_right = view.centre_x + (view.right - view.centre_x) * zone / 100;
        view.zone_top = view.centre_y - (view.centre_y - view.top) * zone / 100;
        view.zone_bottom = view.centre_y + (view.bottom - view.centre_y) * zone / 100;
        view.step_x = static_cast<int>(std::round(9 * c.normalize(0, last.axisValues[0], zone)));
        view.step_y = static_cast<int>(std::round(9 * c.normalize(1, last.axisValues[1], zone)));
        window.set_stick(view);
    }

public:
    ControllerView(LauncherWindow &window, Bindings &profile) : window(window), profile(profile)
    {
        window.on_calibrate([this] { this->window.set_step(CalibrationStep::UpperLeft); });
        window.on_record([this] { record(); });
        window.on_calibration_cancel([this] { this->window.set_step(CalibrationStep::Idle); });
        window.on_calibration_reset([this] {
            this->profile.calibration.erase(last.guid);
            this->window.set_message(CalibrationMessage::Removed);
        });
        timer.start(slint::TimerMode::Repeated, std::chrono::milliseconds(50), [this] { update(); });
    }
};
} // namespace

bool runLauncher(const std::string &title, Bindings &bindings, const std::filesystem::path &file,
                 std::span<const LaunchFlag> flags,
                 const std::function<void(const std::filesystem::path &)> &validateDirectory)
{
    SDL_SetMainReady();
#ifdef __linux__
    const bool gamescope = running_under_gamescope();
    if (gamescope) fit_scale_to_output();
#endif
    Bindings draft = bindings;
    auto window = LauncherWindow::create();
#ifdef __linux__
    if (gamescope) window->window().set_fullscreen(true);
#endif
#ifdef __APPLE__
    window->set_apple_keys(true);
#endif
    window->set_game_title(String(title));
    const auto path = draft.directory.u8string();
    window->set_directory(String(std::string(path.begin(), path.end())));
    std::vector<InputRow> rows;
    for (const auto &action : draft.actions) {
        InputRow row{};
        row.id = String(action.id);
        row.action = String(action.label);
        row.limit = static_cast<int>(std::max<size_t>(2, action.defaults.size()));
        rows.push_back(std::move(row));
    }
    window->set_rows(model(std::move(rows)));
    std::vector<String> labels, axes;
    std::vector<bool> values;
    for (const auto &flag : flags) {
        labels.emplace_back(flag.label);
        values.push_back(draft.flags[flag.id]);
    }
    const auto options = model(std::move(values));
    window->set_option_labels(model(std::move(labels)));
    window->set_option_values(options);
    window->on_option_changed([&](int i, bool value) {
        options->set_row_data(i, value);
        draft.flags[flags[i].id] = value;
    });
    for (const auto &axis : draft.axes) axes.emplace_back(axis.label);
    window->set_axes(model(std::move(axes)));
    auto showPad = [&] { window->set_pad_codes(model<int>({draft.pad.begin(), draft.pad.end()})); };
    showPad();
    window->set_source(draft.source);
    window->set_slot(draft.slot);
    window->set_dead_zone(draft.deadZone);
    ControllerView controller(*window, draft);
    window->on_pad_changed([&](int control, int code) { if (draft.assignPad(control, code)) showPad(); });
    window->on_pad_reset([&] { draft.resetPad(); showPad(); });
    showKeys(*window, draft);
    window->on_binding_changed([&](int row, int slot, const InputBinding &input) {
        const auto count = input.inputs->row_count();
        if (count < 1 || count > 2) return;
        Binding binding{std::string(*input.inputs->row_data(count - 1)), {}};
        if (count == 2) binding.modifier = std::string(*input.inputs->row_data(0));
        if (row >= 0 && slot >= 0 && draft.assignKey(row, slot, binding)) showKeys(*window, draft);
    });
    window->on_binding_removed([&](int i, int slot) {
        auto &row = draft.keys.at(i);
        if (slot >= 0 && static_cast<size_t>(slot) < row.size()) row.erase(row.begin() + slot);
        showKeys(*window, draft);
    });
    window->on_bindings_reset([&] { draft.resetKeys(); showKeys(*window, draft); });
    window->on_browse([&] {
        if (NFD_Init() != NFD_OKAY) { window->set_error_message(NFD_GetError()); return; }
        nfdu8char_t *selected = nullptr;
        std::string current(window->get_directory());
        const auto result = NFD_PickFolderU8(&selected, current.empty() ? nullptr : current.c_str());
        if (result == NFD_OKAY && selected) {
            window->set_directory(selected);
            window->set_error_message("");
            NFD_FreePathU8(selected);
        } else if (result == NFD_ERROR) window->set_error_message(NFD_GetError());
        NFD_Quit();
    });
    bool accepted = false;
    window->on_launch([&] {
        try {
            draft.directory = fromString(window->get_directory());
            validateDirectory(draft.directory);
            draft.slot = window->get_slot();
            draft.source = window->get_source();
            draft.deadZone = static_cast<int>(window->get_dead_zone());
            draft.save(file);
            accepted = true;
            slint::quit_event_loop();
        } catch (const std::exception &e) {
            window->set_error_message(e.what());
        }
    });
    window->on_cancel([] { slint::quit_event_loop(); });
    window->run();
    if (accepted) bindings = std::move(draft);
    return accepted;
}
} // namespace sdl2re
