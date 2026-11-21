#ifndef SONIC_R_RETAIL_DISC_H
#define SONIC_R_RETAIL_DISC_H

#include "saturnllr/disc.h"

#include <algorithm>
#include <stdexcept>

inline saturnllr::DiscFile sonic_r_first_read(saturnllr::Disc &disc, const saturnllr::DiscHeader &header)
{
    const auto &tracks = disc.tracks();
    if (header.product != "MK-81800" || header.revision != "V1.000" || header.region != "U" ||
        header.first_read_address != 0x06004000 || tracks.size() != 21 ||
        !std::all_of(tracks.begin() + 1, tracks.end(), [](const auto &track) {
            return track.type == saturnllr::TrackType::audio;
        }))
        throw std::runtime_error("Expected the North American Sonic R MK-81800 V1.000 pressing");
    const auto boot = disc.first_read_file();
    if (boot.name != "0.BIN;1" || boot.size != 231576)
        throw std::runtime_error("Unexpected Sonic R first-read file");
    return boot;
}

#endif
