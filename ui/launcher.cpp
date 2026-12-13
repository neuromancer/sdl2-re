#include "sdl2-re/launcher.h"
#include "launcher.h"
#include "sdl2-re/launcher_platform.h"
#ifdef SDL2_RE_MT32
#include "sdl2-re/mt32.h"
#endif

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <optional>

namespace sdl2re {
namespace {
using String = slint::SharedString;
template<class T>
std::shared_ptr<slint::VectorModel<T>> model(std::vector<T> rows)
{
    return std::make_shared<slint::VectorModel<T>>(std::move(rows));
}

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

std::string pathText(const std::filesystem::path &path)
{
    const auto text = path.u8string();
    return {text.begin(), text.end()};
}

bool sameDirectory(const std::filesystem::path &left, const std::filesystem::path &right)
{
    std::error_code error;
    return left == right || std::filesystem::equivalent(left, right, error);
}

class InstallationPicker {
    LauncherWindow &window;
    Bindings &profile;
    const InstallationFinder &find;
    std::vector<LauncherInstallation> entries;

    int indexOf(const std::filesystem::path &path) const
    {
        const auto it = std::find_if(entries.begin(), entries.end(), [&](const auto &entry) {
            return sameDirectory(entry.directory, path);
        });
        return it == entries.end() ? -1 : static_cast<int>(it - entries.begin());
    }

    int add(const std::filesystem::path &root, bool remember)
    {
        int first = -1;
        for (auto &entry : find(root)) {
            int index = indexOf(entry.directory);
            const auto matches = [&](const auto &path) { return sameDirectory(path, entry.directory); };
            if (remember && std::ranges::none_of(profile.addedInstallations, matches))
                profile.addedInstallations.push_back(entry.directory);
            if (index < 0) {
                index = static_cast<int>(entries.size());
                entries.push_back(std::move(entry));
            } else entries[index] = std::move(entry);
            if (first < 0) first = index;
        }
        return first;
    }

    void select(int index)
    {
        if (index < 0 || static_cast<size_t>(index) >= entries.size()) return;
        window.set_installation_index(index);
        window.set_directory(String(pathText(entries[index].directory)));
        window.set_error_message("");
    }

    void show(int selected)
    {
        std::vector<String> labels;
        for (const auto &entry : entries) labels.emplace_back(entry.edition + " — " + pathText(entry.directory));
        window.set_installations(model(std::move(labels)));
        select(selected);
    }

public:
    InstallationPicker(LauncherWindow &window, Bindings &profile, const InstallationFinder &find)
        : window(window), profile(profile), find(find)
    {
        window.set_use_installations(true);
        add({}, false);
        for (const auto &path : profile.addedInstallations)
            if (indexOf(path) < 0) add(path, false);
        int selected = -1;
        if (!profile.directory.empty()) {
            selected = indexOf(profile.directory);
            if (selected < 0) selected = add(profile.directory, true);
        }
        show(selected < 0 ? 0 : selected);
        window.on_installation_selected([this](int index) { select(index); });
    }

    void addPath(const std::filesystem::path &path)
    {
        const int selected = add(path, true);
        if (selected < 0) {
            window.set_error_message(String("No supported game installation found in " + pathText(path)));
            return;
        }
        show(selected);
        window.invoke_refresh_artwork();
    }
};

slint::Image titleImage(const LauncherArtwork &art)
{
    const uint64_t count = uint64_t(art.width) * art.height;
    if (count == 0 || count != art.pixels.size() || count > std::numeric_limits<uint32_t>::max()) return {};
    slint::SharedPixelBuffer<slint::Rgba8Pixel> buffer(art.width, art.height);
    std::transform(art.pixels.begin(), art.pixels.end(), buffer.begin(), [](SDL_Color c) {
        return slint::Rgba8Pixel{c.r, c.g, c.b, c.a};
    });
    return slint::Image(std::move(buffer));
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
                 const std::function<void(const std::filesystem::path &)> &validateDirectory,
                 const ArtworkLoader &loadArtwork, const InstallationFinder &findInstallations,
                 std::span<const LauncherSoundDevice> soundDevices)
{
    SDL_SetMainReady();
    const bool gamescope = fitLauncherToGamescope(800, 660);
    Bindings draft = bindings;
    auto window = LauncherWindow::create();
    if (gamescope) window->window().set_fullscreen(true);
#ifdef __APPLE__
    window->set_apple_keys(true);
#endif
    window->set_game_title(String(title));
    std::vector<String> soundLabels;
    int soundIndex = 0;
    for (const auto &device : soundDevices) {
        if (device.id == draft.soundDevice) soundIndex = static_cast<int>(soundLabels.size());
        soundLabels.emplace_back(device.label);
    }
    window->set_sound_devices(model(std::move(soundLabels)));
    window->set_sound_index(soundIndex);
#ifdef SDL2_RE_MT32
    window->set_music_available(true);
    window->set_music_index(draft.flags["mt32"] ? 1 : 0);
    const auto refreshRoms = [&] {
        const auto roms = Mt32Roms::scan(draft.mt32Roms);
        window->set_mt32_ready(roms.ready());
        window->set_mt32_detail(String(roms.detail));
    };
    if (window->get_mt32_selected()) refreshRoms();
    window->on_music_selected([&](bool mt32) {
        draft.flags["mt32"] = mt32;
        if (mt32) refreshRoms();
    });
    window->on_browse_roms([&] {
        FolderPicker dialog;
        const auto choice = dialog.pick(draft.mt32Roms);
        if (choice.status == FolderStatus::Selected) {
            draft.mt32Roms = choice.directory;
            window->set_error_message({});
            refreshRoms();
        } else if (choice.status != FolderStatus::Cancelled)
            window->set_error_message(String(choice.error));
    });
#endif
    std::optional<InstallationPicker> picker;
    if (findInstallations) picker.emplace(*window, draft, findInstallations);
    else window->set_directory(String(pathText(draft.directory)));
    slint::Timer artworkTimer;
    if (loadArtwork) {
        const auto refresh = [&] {
            artworkTimer.start(slint::TimerMode::SingleShot, std::chrono::milliseconds(200), [&] {
                try {
                    const auto directory = fromString(window->get_directory());
                    window->set_title_artwork(picker && directory.empty() ? slint::Image{} : titleImage(loadArtwork(directory)));
                } catch (const std::exception &) {
                    // The data may be unavailable, for example after ejecting a disc.
                    window->set_title_artwork({});
                }
            });
        };
        window->on_refresh_artwork(refresh);
        refresh();
    }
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
        values.push_back(draft.flags.try_emplace(flag.id, flag.defaultValue).first->second);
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
        FolderPicker dialog;
        const auto choice = dialog.pick(fromString(window->get_directory()));
        if (choice.status != FolderStatus::Selected) {
            if (choice.status != FolderStatus::Cancelled)
                window->set_error_message(String(choice.error));
            return;
        }
        try {
            if (picker) picker->addPath(choice.directory);
            else {
                window->set_directory(String(pathText(choice.directory)));
                window->set_error_message("");
            }
        } catch (const std::exception &e) {
            window->set_error_message(e.what());
        }
    });
    bool accepted = false;
    window->on_launch([&] {
        try {
            draft.directory = fromString(window->get_directory());
            if (picker && draft.directory.empty()) {
                window->set_error_message("Choose a game installation first.");
                return;
            }
            validateDirectory(draft.directory);
            const int sound = window->get_sound_index();
            if (sound >= 0 && static_cast<size_t>(sound) < soundDevices.size())
                draft.soundDevice = soundDevices[sound].id;
            draft.slot = window->get_slot();
            draft.source = window->get_source();
            draft.deadZone = static_cast<int>(window->get_dead_zone());
            draft.save(file);
            accepted = true;
            slint::quit_event_loop();
        } catch (const std::exception &e) {
            window->set_error_message(e.what());
            if (picker) window->invoke_refresh_artwork();
        }
    });
    window->on_cancel([] { slint::quit_event_loop(); });
    window->run();
    if (accepted) bindings = std::move(draft);
    return accepted;
}
} // namespace sdl2re
