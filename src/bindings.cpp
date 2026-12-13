#include "sdl2-re/bindings.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <memory>
#include <sstream>
#include <stdexcept>
#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#endif

namespace sdl2re {

bool Calibration::valid() const
{
    for (size_t i = 0; i < low.size(); ++i)
        if (low[i] < 0 || high[i] > 65535 || centre[i] < low[i] || centre[i] > high[i] ||
            centre[i] - low[i] < 256 || high[i] - centre[i] < 256)
            return false;
    return true;
}

float Calibration::normalize(int axis, float value, int deadZone) const
{
    const int position = static_cast<int>(std::lround(32768 + value * (value < 0 ? 32768 : 32767)));
    const int offset = position - centre[axis];
    const int span = offset < 0 ? centre[axis] - low[axis] : high[axis] - centre[axis];
    const float zone = deadZone / 100.0f;
    const float travel = std::abs(static_cast<float>(offset)) / span;
    return std::copysign(std::clamp((travel - zone) / (1 - zone), 0.0f, 1.0f), static_cast<float>(offset));
}

Bindings::Bindings(std::vector<Action> actions, std::vector<Axis> axes,
                   const std::map<std::string, std::string> &defaults)
    : actions(std::move(actions)), axes(std::move(axes))
{
    pad.fill(-1);
    for (int i = 0; i < SDL_PAD_CONTROLS; ++i) {
        const auto it = defaults.find(g_apszSdlPadControls[i]);
        if (it != defaults.end()) assignPad(i, code(it->second));
    }
    defaultPad = pad;
    resetKeys();
}

void Bindings::resetKeys()
{
    keys.clear();
    for (const auto &action : actions) keys.push_back(action.defaults);
}

void Bindings::resetPad() { pad = defaultPad; }

int Bindings::code(std::string_view id) const
{
    for (size_t i = 0; i < actions.size(); ++i)
        if (actions[i].id == id) return static_cast<int>(i);
    const bool reversed = id.starts_with("-");
    if (reversed) id.remove_prefix(1);
    for (size_t i = 0; i < axes.size(); ++i)
        if (axes[i].id == id) return -10 - 2 * static_cast<int>(i) - reversed;
    return -1;
}

bool Bindings::assignPad(int control, int value)
{
    if (control < 0 || control >= SDL_PAD_CONTROLS) return false;
    const bool stick = (control >= 16 && control < 20) || control >= SDL_PAD_STICK_AXIS;
    if (value != -1) {
        if (stick && (value > -10 || value <= -10 - 2 * static_cast<int>(axes.size()))) return false;
        if (!stick && (value < 0 || static_cast<size_t>(value) >= actions.size())) return false;
    }
    pad[control] = value;
    return true;
}

void Bindings::load(const std::filesystem::path &file)
{
    std::ifstream in(file);
    if (!in && std::filesystem::exists(file)) throw std::runtime_error("Cannot read " + file.string());
    resetKeys();
    resetPad();
    source = SDL_PAD_SOURCE_AUTO;
    slot = 0;
    deadZone = 22;
    calibration.clear();
    directory.clear();
    addedInstallations.clear();
    mt32Roms.clear();
    soundDevice.clear();
    flags.clear();
    std::string line, kind, id;
    while (std::getline(in, line)) {
        std::istringstream row(line);
        if (!(row >> kind)) continue;
        if (kind == "device") {
            int layout, device, zone;
            if (row >> layout >> device >> zone && layout >= 0 && layout <= SDL_PAD_SOURCE_STEAM_CONTROLLER &&
                device >= 0 && device <= 1 && zone >= 0 && zone <= 33) {
                source = layout; slot = device; deadZone = zone;
            }
        } else if (kind == "directory" || kind == "installation" || kind == "mt32-roms") {
            std::string path;
            if (row >> std::quoted(path)) {
                std::filesystem::path decoded = std::u8string(path.begin(), path.end());
                if (kind == "directory") directory = std::move(decoded);
                else if (kind == "mt32-roms") mt32Roms = std::move(decoded);
                else if (!decoded.empty() && std::ranges::find(addedInstallations, decoded) == addedInstallations.end())
                    addedInstallations.push_back(std::move(decoded));
            }
        } else if (kind == "sound") {
            std::string device;
            if (row >> std::quoted(device)) soundDevice = std::move(device);
        } else if (kind == "flag") {
            bool value;
            if (row >> id >> value) flags[id] = value;
        } else if (kind == "calibration") {
            Calibration c;
            if (row >> id >> c.low[0] >> c.low[1] >> c.centre[0] >> c.centre[1] >> c.high[0] >> c.high[1] && c.valid())
                calibration[id] = c;
        } else if (kind == "pad") {
            std::string function;
            if (!(row >> id >> function)) continue;
            const auto it = std::find(std::begin(g_apszSdlPadControls), std::end(g_apszSdlPadControls), id);
            if (it != std::end(g_apszSdlPadControls) && (function == "none" || code(function) != -1))
                assignPad(static_cast<int>(it - std::begin(g_apszSdlPadControls)), code(function));
        } else if (kind == "key") {
            size_t count;
            if (!(row >> id >> count) || count > 8) continue;
            const int index = code(id);
            if (index < 0) continue;
            std::vector<Binding> bindings(count);
            for (auto &binding : bindings)
                row >> std::quoted(binding.input) >> std::quoted(binding.modifier);
            if (row && std::none_of(bindings.begin(), bindings.end(), [](const auto &b) { return b.input.empty(); }))
                keys[index] = std::move(bindings);
        }
    }
}

void Bindings::save(const std::filesystem::path &file) const
{
    // Use a different temporary name for each writer. Atomic replacement also
    // keeps the last valid profile if writing fails or the launcher is killed.
    if (file.has_parent_path()) std::filesystem::create_directories(file.parent_path());
    const auto pid =
#ifdef _WIN32
        GetCurrentProcessId();
#else
        getpid();
#endif
    auto temp = file;
    temp += ".tmp-" + std::to_string(pid) + "-" + std::to_string(SDL_GetPerformanceCounter());
    try {
        std::ofstream out;
        out.exceptions(std::ios::badbit | std::ios::failbit);
        out.open(temp);
        const auto path = directory.u8string();
        out << "directory " << std::quoted(std::string(path.begin(), path.end())) << '\n';
        if (!soundDevice.empty()) out << "sound " << std::quoted(soundDevice) << '\n';
        if (!mt32Roms.empty()) {
            const auto utf8 = mt32Roms.u8string();
            out << "mt32-roms " << std::quoted(std::string(utf8.begin(), utf8.end())) << '\n';
        }
        for (const auto &installation : addedInstallations) {
            const auto utf8 = installation.u8string();
            out << "installation " << std::quoted(std::string(utf8.begin(), utf8.end())) << '\n';
        }
        for (const auto &[id, value] : flags) out << "flag " << id << ' ' << value << '\n';
        out << "device " << source << ' ' << slot << ' ' << deadZone << '\n';
        for (const auto &[guid, c] : calibration)
            out << "calibration " << guid << ' ' << c.low[0] << ' ' << c.low[1] << ' ' << c.centre[0]
                << ' ' << c.centre[1] << ' ' << c.high[0] << ' ' << c.high[1] << '\n';
        for (size_t i = 0; i < actions.size(); ++i) {
            if (keys[i] == actions[i].defaults) continue;
            out << "key " << actions[i].id << ' ' << keys[i].size();
            for (const auto &b : keys[i]) out << ' ' << std::quoted(b.input) << ' ' << std::quoted(b.modifier);
            out << '\n';
        }
        for (int i = 0; i < SDL_PAD_CONTROLS; ++i) {
            if (pad[i] == defaultPad[i]) continue;
            std::string id = "none";
            if (pad[i] >= 0) id = actions[pad[i]].id;
            if (pad[i] <= -10) {
                const int axis = -10 - pad[i];
                id = (axis % 2 ? "-" : "") + axes[axis / 2].id;
            }
            out << "pad " << g_apszSdlPadControls[i] << ' ' << id << '\n';
        }
        out.close();
#ifdef _WIN32
        if (!MoveFileExW(temp.c_str(), file.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
            throw std::system_error(GetLastError(), std::system_category(), "replacing control settings");
#else
        std::filesystem::rename(temp, file);
#endif
    } catch (...) {
        std::error_code ignored;
        std::filesystem::remove(temp, ignored);
        throw;
    }
}

std::filesystem::path preferenceFile(const char *organization, const char *application)
{
    std::unique_ptr<char, decltype(&SDL_free)> path(SDL_GetPrefPath(organization, application), SDL_free);
    if (!path) throw std::runtime_error(SDL_GetError());
    const std::string_view text(path.get());
    return std::filesystem::path(std::u8string(text.begin(), text.end())) / "controls.cfg";
}
} // namespace sdl2re
