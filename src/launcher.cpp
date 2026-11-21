#include "launcher_profile.h"
#include "retail_disc.h"
#include "sha256.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <string>
#include <vector>

extern "C" int saturn_runner_main(int argc, char **argv);

namespace {

namespace fs = std::filesystem;

struct Preferences {
    std::string bios, disc;
    int aspect = 1;
    int scale = 3;
    int fullscreen = 0;
    int volume = 100;
    int skip_launcher = 0;
};

Preferences read_preferences(const std::string &path)
{
    Preferences prefs;
    std::ifstream input(fs::u8path(path));
    for (std::string key; input >> key;) {
        if (key == "bios") input >> std::quoted(prefs.bios);
        else if (key == "disc") input >> std::quoted(prefs.disc);
        else if (key == "aspect") input >> prefs.aspect;
        else if (key == "scale") input >> prefs.scale;
        else if (key == "fullscreen") input >> prefs.fullscreen;
        else if (key == "volume") input >> prefs.volume;
        else if (key == "skip_launcher") input >> prefs.skip_launcher;
        else input.ignore(4096, '\n');
    }
    return prefs;
}

bool write_preferences(const std::string &path, const Preferences &prefs)
{
    const std::string temporary = path + "." + std::to_string(SDL_GetPerformanceCounter()) + ".tmp";
    std::ofstream output(fs::u8path(temporary), std::ios::trunc);
    output << "bios " << std::quoted(prefs.bios) << "\ndisc " << std::quoted(prefs.disc)
           << "\naspect " << prefs.aspect << "\nscale " << prefs.scale
           << "\nfullscreen " << prefs.fullscreen << "\nvolume " << prefs.volume
           << "\nskip_launcher " << prefs.skip_launcher << '\n';
    output.close();
    if (output && SDL_RenamePath(temporary.c_str(), path.c_str()))
        return true;
    SDL_RemovePath(temporary.c_str());
    return false;
}

int verify_bios(void *, const char *path, const char *, RecompLauncherCBiosVerify *result)
{
    *result = {};
    if (!path || !*path) {
        std::snprintf(result->detail, sizeof(result->detail), "Choose the NTSC-U MPR-17933 Saturn BIOS.");
        return 1;
    }
    static constexpr uint8_t expected[] = {
        0x96, 0xe1, 0x06, 0xf7, 0x40, 0xab, 0x44, 0x8c, 0xf8, 0x9f, 0x0d, 0xd4, 0x9d, 0xfb, 0xac, 0x7f,
        0xe5, 0x39, 0x1c, 0xb6, 0xbd, 0x6e, 0x14, 0xad, 0x5e, 0x30, 0x61, 0xc1, 0x33, 0x30, 0x26, 0x6f,
    };
    std::vector<uint8_t> bytes(512 * 1024);
    std::ifstream input(fs::u8path(path), std::ios::binary);
    if (input.read(reinterpret_cast<char *>(bytes.data()), bytes.size()) && input.peek() == EOF) {
        uint8_t actual[32];
        recompui_sha256_compute(bytes.data(), bytes.size(), actual);
        result->ok = std::memcmp(expected, actual, sizeof(expected)) == 0;
    }
    std::snprintf(result->detail, sizeof(result->detail), "%s", result->ok ? "NTSC-U MPR-17933 verified" :
                  "This build requires the original NTSC-U MPR-17933 BIOS.");
    return 1;
}

int verify_disc(const char *path, RecompLauncherCDiscVerify *result)
{
    *result = {};
    if (!path || !*path)
        return 1;
    result->verdict = 3;
    std::snprintf(result->expected_serials, sizeof(result->expected_serials), "MK-81800 V1.000");
    try {
        saturnllr::Disc disc(fs::u8path(path));
        const auto header = disc.read_saturn_header();
        result->track_count = (int)disc.tracks().size();
        std::snprintf(result->serial, sizeof(result->serial), "%s", header.product.c_str());
        result->serial_status = RECOMP_SERIAL_NOT_LISTED;
        sonic_r_first_read(disc, header);
        result->iso_ok = 1;
        result->verdict = 1;
        result->serial_status = RECOMP_SERIAL_LISTED;
        std::snprintf(result->region, sizeof(result->region), "NTSC-U");
    } catch (const std::exception &) {
        // The launcher reports an unreadable or unsupported CUE for this path.
    }
    return 1;
}

bool ready_to_play(const Preferences &prefs)
{
    RecompLauncherCBiosVerify bios_result{};
    RecompLauncherCDiscVerify disc_result{};
    verify_bios(nullptr, prefs.bios.c_str(), prefs.disc.c_str(), &bios_result);
    verify_disc(prefs.disc.c_str(), &disc_result);
    return bios_result.ok && disc_result.verdict == 1;
}

int play_game(const char *exe, const Preferences &prefs, const std::string &battery)
{
    std::vector<std::string> arguments = {exe, prefs.bios, "--window", "--disc", prefs.disc,
        "--battery", battery, "--window-scale", std::to_string(std::clamp(prefs.scale, 1, 8)),
        "--fullscreen", std::to_string(std::clamp(prefs.fullscreen, 0, 2)),
        "--volume", std::to_string(std::clamp(prefs.volume, 0, 100))};
    if (prefs.aspect != 0) arguments.emplace_back("--fit-to-screen");
    std::vector<char *> native;
    for (auto &argument : arguments) native.push_back(argument.data());
    native.push_back(nullptr);
    return saturn_runner_main((int)arguments.size(), native.data());
}

int open_launcher(int argc, char **argv, int option_start, bool force_launcher)
{
    std::string initial_bios, initial_disc, battery;
    fs::path folder;
    for (int i = option_start; i + 1 < argc; i += 2) {
        const std::string option = argv[i];
        if (option == "--bios") {
            initial_bios = argv[i + 1];
        } else if (option == "--disc") {
            initial_disc = argv[i + 1];
        } else if (option == "--battery") {
            battery = argv[i + 1];
        } else if (option == "--profile-dir") {
            folder = fs::u8path(argv[i + 1]);
        } else {
            std::fprintf(stderr, "Unknown launcher option %s\n", argv[i]);
            return 2;
        }
    }
    if ((argc - option_start) % 2 != 0) {
        std::fputs("Pass paths after --bios, --disc, --battery and --profile-dir.\n", stderr);
        return 2;
    }
    if (folder.empty()) {
        char *storage = SDL_GetPrefPath("SonicRRecomp", "Sonic R");
        if (!storage) {
            std::fprintf(stderr, "Could not open the Sonic R preferences directory. %s\n", SDL_GetError());
            return 2;
        }
        folder = fs::u8path(storage);
        SDL_free(storage);
    } else {
        std::error_code error;
        fs::create_directories(folder, error);
        if (error) {
            std::fprintf(stderr, "Could not create the Sonic R profile directory. %s\n", error.message().c_str());
            return 2;
        }
    }
    const std::string settings_path = (folder / "launcher-settings.txt").u8string();
    const std::string ui_config_path = (folder / "config.ini").u8string();
    if (battery.empty()) battery = (folder / "Sonic R.battery").u8string();
    Preferences prefs = read_preferences(settings_path);
    if (prefs.bios.empty()) prefs.bios = initial_bios;
    if (prefs.disc.empty()) prefs.disc = initial_disc;
    if (!force_launcher && prefs.skip_launcher && ready_to_play(prefs))
        return play_game(argv[0], prefs, battery);

    RecompLauncherCSettings settings{};
    settings.aspect_index = std::clamp(prefs.aspect, 0, 1);
    settings.window_scale = std::clamp(prefs.scale, 1, 8);
    settings.fullscreen = std::clamp(prefs.fullscreen, 0, 2);
    settings.volume = std::clamp(prefs.volume, 0, 100);
    settings.skip_launcher = prefs.skip_launcher != 0;
    std::snprintf(settings.bios_path, sizeof(settings.bios_path), "%s", prefs.bios.c_str());

    static const char *const aspects[] = {"Original (4:3)", "Fit to screen"};
    RecompLauncherCGameInfo game{};
    launcher_profile_apply("saturn", &game);
    game.name = "Sonic R";
    game.region = "North America";
    game.widescreen_supported = 1;
    game.aspect_labels = aspects;
    game.num_aspect_labels = 2;
    game.aspect_mask = 3;
    game.bios_name = "Sega Saturn BIOS";
    game.bios_verify_for_rom = verify_bios;
    game.disc_verify = verify_disc;
    game.boxart_path = "assets/img/sonic-r-cover.png";
    game.config_path = ui_config_path.c_str();
    game.host_persists_paths = 1;
    game.linear_filter_hidden = 1;

    char selected[4096] = {};
    const int result = recomp_launcher_run_window(game.name, &settings, &game, nullptr,
                                                  prefs.disc.c_str(), selected, sizeof(selected));
    if (result != RECOMP_LAUNCHER_RESULT_LAUNCH && result != RECOMP_LAUNCHER_RESULT_QUIT) {
        std::fputs("The Sonic R launcher could not open.\n", stderr);
        return 2;
    }
    prefs.bios = settings.bios_path;
    if (result == RECOMP_LAUNCHER_RESULT_LAUNCH) prefs.disc = selected;
    prefs.aspect = settings.aspect_index;
    prefs.scale = settings.window_scale;
    prefs.fullscreen = settings.fullscreen;
    prefs.volume = settings.volume;
    prefs.skip_launcher = settings.skip_launcher != 0;
    if (!write_preferences(settings_path, prefs))
        std::fprintf(stderr, "Could not save Sonic R launcher settings at %s.\n", settings_path.c_str());
    if (result == RECOMP_LAUNCHER_RESULT_QUIT)
        return 0;

    if (!ready_to_play(prefs)) {
        std::fputs("Sonic R needs its verified Saturn BIOS and retail CUE before Play.\n", stderr);
        return 2;
    }
    return play_game(argv[0], prefs, battery);
}

} // namespace

int main(int argc, char **argv)
{
    if (argc < 2)
        return open_launcher(argc, argv, argc, false);
    if (std::strcmp(argv[1], "--launcher") == 0)
        return open_launcher(argc, argv, 2, true);
    if (std::strcmp(argv[1], "--bios") == 0 || std::strcmp(argv[1], "--disc") == 0 ||
        std::strcmp(argv[1], "--battery") == 0 || std::strcmp(argv[1], "--profile-dir") == 0)
        return open_launcher(argc, argv, 1, false);
    return saturn_runner_main(argc, argv);
}
