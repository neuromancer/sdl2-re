#pragma once

#include <array>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>
#include <mt32emu/c_interface/c_interface.h>

namespace sdl2re {
using Mt32Context = std::unique_ptr<mt32emu_data, decltype(&mt32emu_free_context)>;

class Mt32Roms {
public:
    static Mt32Roms scan(const std::filesystem::path &directory);
    bool ready() const { return !control[0].empty(); }
    std::string detail;

    // Munt borrows complete ROM images. Keep this ROM set alive while using the synth.
    Mt32Context open(unsigned sampleRate) const;

private:
    using Image = std::array<std::vector<uint8_t>, 2>;
    Image control, pcm;
};
}
