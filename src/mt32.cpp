#include "sdl2-re/mt32.h"

#include <SDL_log.h>
#include <fstream>
#include <map>
#include <set>
#include <string_view>
#include <mt32emu/mt32emu.h>

namespace sdl2re {
namespace {
mt32emu_report_handler_version MT32EMU_C_CALL reportVersion(mt32emu_report_handler_i)
{
    return MT32EMU_REPORT_HANDLER_VERSION_0;
}

void MT32EMU_C_CALL reportDebug(void *, const char *format, va_list args)
{
    // Munt 2.8.6 reports a valid note on an unassigned rhythm key through this format.
    if (std::string_view(format) == "%s: Attempted to play unmapped key %d (velocity %d)") {
        SDL_LogMessageV(SDL_LOG_CATEGORY_AUDIO, SDL_LOG_PRIORITY_DEBUG, format, args);
        return;
    }
    MT32Emu::ReportHandler{}.printDebug(format, args);
}

constexpr mt32emu_report_handler_i_v0 reports{.getVersionID = reportVersion, .printDebug = reportDebug};
}

Mt32Roms Mt32Roms::scan(const std::filesystem::path &directory)
{
    using namespace MT32Emu;
    namespace fs = std::filesystem;
    Mt32Roms result;
    if (directory.empty()) {
        result.detail = "Choose a folder containing MT-32 or CM-32L ROMs.";
        return result;
    }

    std::map<std::string, std::vector<uint8_t>> files;
    std::set<uintmax_t> sizes;
    for (auto list = ROMInfo::getAllROMInfos(); *list; ++list) sizes.insert((*list)->fileSize);
    std::error_code error;
    fs::directory_iterator it(directory, error), end;
    if (error) {
        result.detail = "Cannot open the selected ROM folder.";
        return result;
    }
    for (; it != end; it.increment(error)) {
        if (error) break;
        std::error_code fileError;
        if (!it->is_regular_file(fileError)) continue;
        const auto size = it->file_size(fileError);
        if (fileError || !sizes.contains(size)) continue;
        std::vector<uint8_t> data(static_cast<size_t>(size));
        std::ifstream input(it->path(), std::ios::binary);
        if (!input.read(reinterpret_cast<char *>(data.data()), data.size())) continue;
        ArrayFile candidate(data.data(), data.size());
        if (const auto *rom = ROMInfo::getROMInfo(&candidate))
            files.try_emplace(rom->sha1Digest, std::move(data));
    }
    // wc1-re's order when a folder contains several complete machines.
    constexpr std::string_view preference[] = {"cm32l_1_02", "cm32l_1_00", "mt32_1_07", "mt32_1_06",
        "mt32_1_05", "mt32_1_04", "mt32_bluer", "mt32_2_07", "mt32_2_06", "mt32_2_04", "mt32_2_03", "cm32ln_1_00"};
    for (auto id : preference) {
        for (auto machines = MachineConfiguration::getAllMachineConfigurations(); *machines; ++machines) {
            if (id != (*machines)->getMachineID()) continue;
            const auto match = [&](ROMInfo::Type type) {
                const ROMInfo *pair = nullptr;
                for (auto list = (*machines)->getCompatibleROMInfos(); *list; ++list) {
                    const ROMInfo *rom = *list;
                    if (rom->type != type || !files.contains(rom->sha1Digest)) continue;
                    if (rom->pairType == ROMInfo::Full) return rom;
                    if (rom->pairROMInfo && files.contains(rom->pairROMInfo->sha1Digest)) pair = rom;
                }
                return pair;
            };
            const auto *ctrl = match(ROMInfo::Control), *wave = match(ROMInfo::PCM);
            if (!ctrl || !wave) continue;
            const auto take = [&](const ROMInfo &rom, Image &image) {
                image[0] = std::move(files.at(rom.sha1Digest));
                if (rom.pairROMInfo) image[1] = std::move(files.at(rom.pairROMInfo->sha1Digest));
            };
            take(*ctrl, result.control);
            take(*wave, result.pcm);
            result.detail = std::string(ctrl->description) + " + " + wave->description;
            return result;
        }
    }
    result.detail = files.empty() ? "No MT-32 or CM-32L ROMs found." : "A matching control ROM and PCM ROM are required.";
    return result;
}

Mt32Context Mt32Roms::open(unsigned sampleRate) const
{
    Mt32Context context(nullptr, mt32emu_free_context);
    if (!ready()) return context;
    context.reset(mt32emu_create_context({.v0 = &reports}, nullptr));
    const auto add = [&](const Image &rom) {
        const auto &a = rom[0], &b = rom[1];
        return b.empty() ? mt32emu_add_rom_data(context.get(), a.data(), a.size(), nullptr) :
            mt32emu_merge_and_add_rom_data(context.get(), a.data(), a.size(), nullptr, b.data(), b.size(), nullptr);
    };
    if (context && add(control) > 0 && add(pcm) > 0) {
        mt32emu_set_analog_output_mode(context.get(), mt32emu_get_best_analog_output_mode(sampleRate));
        mt32emu_set_stereo_output_samplerate(context.get(), sampleRate);
        if (mt32emu_open_synth(context.get()) == MT32EMU_RC_OK) return context;
    }
    context.reset();
    return context;
}
}
