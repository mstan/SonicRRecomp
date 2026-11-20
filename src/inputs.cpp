#include "saturnllr/disc.h"

#include <algorithm>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <string_view>

namespace {

void extract(saturnllr::Disc &disc, uint32_t lba, uint32_t size,
             const std::filesystem::path &path)
{
    std::ofstream output(path, std::ios::binary);
    if (!output)
        throw std::runtime_error("Cannot create boot input");
    while (size) {
        const auto sector = disc.read_mode1(lba++);
        const auto length = std::min<size_t>(size, sector.size());
        output.write(reinterpret_cast<const char *>(sector.data()), length);
        size -= static_cast<uint32_t>(length);
    }
    output.close();
    if (!output)
        throw std::runtime_error("Could not write boot input");
}

} // namespace

int main(int argc, char **argv)
{
    if (argc != 2 && (argc != 4 || std::string_view(argv[2]) != "--extract-boot")) {
        std::cerr << "usage: sonic-r-inputs <disc.cue> [--extract-boot <new-directory>]\n";
        return 2;
    }
    try {
        saturnllr::Disc disc(std::filesystem::u8path(argv[1]));
        const auto header = disc.read_saturn_header();
        const auto &tracks = disc.tracks();
        if (header.product != "MK-81800" || header.revision != "V1.000" ||
            header.region != "U" || header.first_read_address != 0x06004000 ||
            tracks.size() != 21 ||
            !std::all_of(tracks.begin() + 1, tracks.end(), [](const auto &track) {
                return track.type == saturnllr::TrackType::audio;
            }))
            throw std::runtime_error("Expected the North American Sonic R MK-81800 V1.000 pressing");
        const auto boot = disc.first_read_file();
        if (boot.name != "0.BIN;1" || boot.size > 0x06100000 - header.first_read_address)
            throw std::runtime_error("Unexpected Sonic R first-read file");

        // Prove that each track is readable at its indexed start and end.
        for (const auto &track : tracks) {
            disc.read_raw(track.start_lba);
            disc.read_raw(track.end_lba - 1);
        }
        std::cout << header.title << "  " << header.product << ' ' << header.revision << '\n';
        std::cout << "Initial program " << header.initial_program_size << " bytes\n";
        std::cout << boot.name << "  LBA " << boot.lba << "  " << boot.size
                  << " bytes  load address 0x" << std::hex << std::setw(8)
                  << std::setfill('0') << header.first_read_address << std::dec << '\n';
        for (size_t i = 0; i < tracks.size(); ++i) {
            const auto &track = tracks[i];
            std::cout << "Track " << i + 1 << "  "
                      << (track.type == saturnllr::TrackType::mode1 ? "DATA" : "AUDIO")
                      << "  LBA " << track.start_lba << '\n';
        }
        std::cout << "Lead-out LBA " << tracks.back().end_lba << '\n';

        if (argc == 4) {
            const auto destination = std::filesystem::u8path(argv[3]);
            if (!std::filesystem::create_directory(destination))
                throw std::runtime_error("Boot input directory already exists");
            extract(disc, 0, header.initial_program_size, destination / "initial-program.bin");
            extract(disc, boot.lba, boot.size, destination / "first-read.bin");
        }
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
