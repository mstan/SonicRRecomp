#include "launcher_profile.h"
#include "desktop.h"
#include "retail_disc.h"
#include "sha256.h"
#include "recomp_persistence/atomic_file.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iterator>
#include <sstream>
#include <string>
#include <vector>

extern "C" int saturn_runner_main(int argc, char **argv);

namespace {

namespace fs = std::filesystem;

constexpr int refresh_rates[] = {90, 120, 144, 165, 180, 240, 360};
constexpr int sample_counts[] = {2, 4, 8, 16};

struct Preferences {
    std::string bios, disc;
    bool widescreen = true;
    bool diagnostics = true;
    bool interpolation = false;
    bool supersampling = true;
    int target_fps = 120;
    int samples = 2;
    int scale = 3;
    int fullscreen = 0;
    int volume = 100;
    int skip_launcher = 0;
    bool input_saved = false;
    SaturnDesktopInput input[SATURN_INPUT_PORTS];

    Preferences() { saturn_desktop_default_input(input); }
};

Preferences read_preferences(const std::string &path)
{
    Preferences prefs;
    std::ifstream input(fs::u8path(path));
    for (std::string key; input >> key;) {
        if (key == "bios") input >> std::quoted(prefs.bios);
        else if (key == "disc") input >> std::quoted(prefs.disc);
        else if (key == "aspect") {
            int value = 1;
            if (input >> value) prefs.widescreen = value > 0;
        }
        else if (key == "diagnostics") {
            int value = 1;
            if (input >> value) prefs.diagnostics = value > 0;
        }
        else if (key == "interpolation") input >> prefs.interpolation;
        else if (key == "supersampling") input >> prefs.supersampling;
        else if (key == "target_fps") input >> prefs.target_fps;
        else if (key == "samples") input >> prefs.samples;
        else if (key == "scale") input >> prefs.scale;
        else if (key == "fullscreen") input >> prefs.fullscreen;
        else if (key == "volume") input >> prefs.volume;
        else if (key == "skip_launcher") input >> prefs.skip_launcher;
        else if (key == "controller1" || key == "controller2") {
            SaturnDesktopInput &port = prefs.input[key == "controller1" ? 0 : 1];
            std::string guid;
            input >> port.source >> port.deadzone >> port.order >> std::quoted(guid);
            for (int &keycode : port.keys) input >> keycode;
            for (int &binding : port.pad) input >> binding;
            port.source = std::clamp(port.source, int(SATURN_INPUT_NONE), int(SATURN_INPUT_GAMEPAD));
            port.deadzone = std::clamp(port.deadzone, 0, 100);
            port.order = std::max(port.order, 1u);
            if (guid.size() == sizeof(port.guid) - 1)
                std::memcpy(port.guid, guid.c_str(), sizeof(port.guid));
            prefs.input_saved |= bool(input);
        }
        else input.ignore(4096, '\n');
    }
    if (std::find(std::begin(refresh_rates), std::end(refresh_rates), prefs.target_fps) == std::end(refresh_rates))
        prefs.target_fps = 120;
    if (std::find(std::begin(sample_counts), std::end(sample_counts), prefs.samples) == std::end(sample_counts))
        prefs.samples = 2;
    return prefs;
}

bool write_preferences(const std::string &path, const Preferences &prefs)
{
    std::ostringstream output;
    output << "bios " << std::quoted(prefs.bios) << "\ndisc " << std::quoted(prefs.disc)
           << "\naspect " << prefs.widescreen << "\ndiagnostics " << prefs.diagnostics << "\nscale " << prefs.scale
           << "\ninterpolation " << prefs.interpolation << "\ntarget_fps " << prefs.target_fps
           << "\nsupersampling " << prefs.supersampling << "\nsamples " << prefs.samples
           << "\nfullscreen " << prefs.fullscreen << "\nvolume " << prefs.volume
           << "\nskip_launcher " << prefs.skip_launcher << '\n';
    for (unsigned i = 0; i < SATURN_INPUT_PORTS; ++i) {
        const SaturnDesktopInput &port = prefs.input[i];
        output << "controller" << i + 1 << ' ' << port.source << ' ' << port.deadzone
               << ' ' << port.order << ' ' << std::quoted(port.guid);
        for (int keycode : port.keys) output << ' ' << keycode;
        for (int binding : port.pad) output << ' ' << binding;
        output << '\n';
    }
    std::string bytes = output.str();
#ifdef _WIN32
    // Match the previous Windows text-stream file bytes.
    std::string native;
    native.reserve(bytes.size());
    for (char byte : bytes) {
        if (byte == '\n') native += '\r';
        native += byte;
    }
    bytes = std::move(native);
#endif
    return output && recomp_atomic_file_store(path.c_str(), bytes.data(), bytes.size());
}

struct ModChoice {
    const char *id, *label, *suffix;
    int Preferences::*value;
    int initial;
    const int *choices;
    int count;
};

struct LauncherMod {
    const char *package, *feature, *package_name, *name, *group, *description;
    bool Preferences::*enabled;
    const ModChoice *option = nullptr;
};

#ifdef SATURNLLR_GPU_VIDEO
constexpr ModChoice fps_option{"rate", "Target frame rate", " FPS", &Preferences::target_fps, 120,
                               refresh_rates, std::size(refresh_rates)};
constexpr ModChoice sampling_option{"samples", "Samples per pixel", "x", &Preferences::samples, 2,
                                    sample_counts, std::size(sample_counts)};
#endif

constexpr LauncherMod launcher_mods[] = {
    {"widescreen", "adaptive-fit", "Widescreen", "Adaptive Fit to Screen", "Presentation",
     "Show more of the race as the window widens. Turn off for the original 4:3 view.", &Preferences::widescreen},
    {"diagnostics", "record-gameplay", "Diagnostics", "Diagnostics", "Diagnostics",
     "Save a replayable session with controller input, display changes, and a copy of your starting Saturn save.", &Preferences::diagnostics},
#ifdef SATURNLLR_GPU_VIDEO
    {"frame-interpolation", "interpolation", "Frame Interpolation", "Frame Interpolation", "Presentation",
     "Generate motion-interpolated frames between Saturn fields. Adds up to one field of display latency.",
     &Preferences::interpolation, &fps_option},
    {"supersampling", "supersampling", "Supersampling", "Supersampling", "Presentation",
     "Render multiple samples per pixel and average them to smooth edges. Higher settings use more GPU time.",
     &Preferences::supersampling, &sampling_option},
#endif
};

int mod_count(void *) { return sizeof(launcher_mods) / sizeof(*launcher_mods); }

int mod_package(void *context, int index, RecompLauncherCModPackage *out)
{
    if (!out || index < 0 || index >= mod_count(context)) return 0;
    const LauncherMod &mod = launcher_mods[index];
    *out = {};
    std::snprintf(out->id, sizeof(out->id), "%s", mod.package);
    std::snprintf(out->name, sizeof(out->name), "%s", mod.package_name);
    std::snprintf(out->version, sizeof(out->version), "1");
    std::snprintf(out->description, sizeof(out->description), "%s", mod.description);
    out->enabled = static_cast<Preferences *>(context)->*mod.enabled;
    return 1;
}

int mod_feature(void *context, int index, RecompLauncherCModFeature *out)
{
    if (!out || index < 0 || index >= mod_count(context)) return 0;
    const LauncherMod &mod = launcher_mods[index];
    *out = {};
    std::snprintf(out->id, sizeof(out->id), "%s", mod.feature);
    std::snprintf(out->package_id, sizeof(out->package_id), "%s", mod.package);
    std::snprintf(out->package_name, sizeof(out->package_name), "%s", mod.package_name);
    std::snprintf(out->package_version, sizeof(out->package_version), "1");
    std::snprintf(out->name, sizeof(out->name), "%s", mod.name);
    std::snprintf(out->group, sizeof(out->group), "%s", mod.group);
    std::snprintf(out->description, sizeof(out->description), "%s", mod.description);
    out->enabled = static_cast<Preferences *>(context)->*mod.enabled;
    out->option_count = mod.option ? 1 : 0;
    return 1;
}

const LauncherMod *find_mod(const char *package, const char *feature)
{
    if (!package) return nullptr;
    for (const LauncherMod &mod : launcher_mods) {
        if (!std::strcmp(package, mod.package) && (!feature || !std::strcmp(feature, mod.feature)))
            return &mod;
    }
    return nullptr;
}

int enable_mod(void *context, const char *package, const char *feature, int enabled)
{
    const LauncherMod *mod = find_mod(package, feature);
    if (!mod) return 0;
    static_cast<Preferences *>(context)->*mod->enabled = enabled != 0;
    return 1;
}

int mod_option(void *context, const char *package, const char *feature, int index, RecompLauncherCModOption *out)
{
    const LauncherMod *mod = find_mod(package, feature);
    if (!mod || !mod->option || index != 0 || !out) return 0;
    const ModChoice &option = *mod->option;
    *out = {};
    std::snprintf(out->id, sizeof(out->id), "%s", option.id);
    std::snprintf(out->label, sizeof(out->label), "%s", option.label);
    std::snprintf(out->value, sizeof(out->value), "%d", static_cast<Preferences *>(context)->*option.value);
    std::snprintf(out->default_value, sizeof(out->default_value), "%d", option.initial);
    out->type = RECOMP_MOD_OPTION_CHOICE;
    out->choice_count = option.count;
    return 1;
}

int mod_choice(void *, const char *package, const char *feature, const char *id, int index, RecompLauncherCModChoice *out)
{
    const LauncherMod *mod = find_mod(package, feature);
    if (!mod || !mod->option || !id || std::strcmp(id, mod->option->id) || !out ||
        index < 0 || index >= mod->option->count)
        return 0;
    const int value = mod->option->choices[index];
    *out = {};
    std::snprintf(out->value, sizeof(out->value), "%d", value);
    std::snprintf(out->label, sizeof(out->label), "%d%s", value, mod->option->suffix);
    return 1;
}

int mod_set_option(void *context, const char *package, const char *feature, const char *id, const char *value)
{
    const LauncherMod *mod = find_mod(package, feature);
    if (!mod || !mod->option || !id || !value || std::strcmp(id, mod->option->id)) return 0;
    const ModChoice &option = *mod->option;
    for (int i = 0; i < option.count; ++i) {
        if (std::to_string(option.choices[i]) == value) {
            static_cast<Preferences *>(context)->*option.value = option.choices[i];
            return 1;
        }
    }
    return 0;
}

int enable_mod_package(void *context, const char *package, int enabled)
{
    return enable_mod(context, package, nullptr, enabled);
}

int enable_mod_feature(void *context, const char *package, const char *feature, int enabled)
{
    return feature && enable_mod(context, package, feature, enabled);
}

void launcher_input(RecompLauncherCSettings &settings, const SaturnDesktopInput input[2])
{
    uint32_t selected[SATURN_INPUT_PORTS];
    saturn_desktop_find_gamepads(input, selected);
    for (unsigned i = 0; i < SATURN_INPUT_PORTS; ++i) {
        settings.player_src[i] = input[i].source;
        settings.deadzone[i] = input[i].deadzone;
        std::copy_n(input[i].keys, SATURN_INPUT_BUTTONS, settings.player_key_bind[i]);
        std::copy_n(input[i].pad, SATURN_INPUT_BUTTONS, settings.player_pad_bind[i]);
        std::snprintf(settings.player_gamepad_guid[i], sizeof(settings.player_gamepad_guid[i]), "%s", input[i].guid);
        settings.player_gamepad_instance[i] = selected[i] ? selected[i] + 1 : 0;
    }
}

void save_input(Preferences &prefs, const RecompLauncherCSettings &settings)
{
    for (unsigned i = 0; i < SATURN_INPUT_PORTS; ++i) {
        SaturnDesktopInput &port = prefs.input[i];
        port.source = settings.player_src[i];
        port.deadzone = std::clamp(settings.deadzone[i], 0, 100);
        std::copy_n(settings.player_key_bind[i], SATURN_INPUT_BUTTONS, port.keys);
        std::copy_n(settings.player_pad_bind[i], SATURN_INPUT_BUTTONS, port.pad);
        if (port.source != SATURN_INPUT_GAMEPAD) {
            port.guid[0] = '\0';
            port.order = 1;
            port.instance = 0;
            continue;
        }
        const char *guid = settings.player_gamepad_guid[i];
        if (std::strcmp(port.guid, guid)) {
            std::snprintf(port.guid, sizeof(port.guid), "%.32s", guid);
            port.order = 1;
        }
        const uint32_t instance = settings.player_gamepad_instance[i];
        port.instance = 0;
        if (instance) saturn_desktop_remember_gamepad(&port, instance - 1);
    }
    prefs.input_saved = true;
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

int play_game(const char *exe, const Preferences &prefs, const std::string &battery, const fs::path &profile)
{
    std::vector<std::string> arguments = {exe, prefs.bios, "--window", "--disc", prefs.disc,
        "--battery", battery, "--window-scale", std::to_string(std::clamp(prefs.scale, 1, 8)),
        "--fullscreen", std::to_string(std::clamp(prefs.fullscreen, 0, 2)),
        "--volume", std::to_string(std::clamp(prefs.volume, 0, 100))};
    // Ephemeral native review controls do not change saved player preferences.
    if (const char *port = std::getenv("SATURNLLR_REVIEW_PORT")) {
        arguments.insert(arguments.end(), {"--perf-port", port, "--start-paused"});
        if (const char *replay = std::getenv("SATURNLLR_REVIEW_REPLAY"))
            arguments.insert(arguments.end(), {"--pad-replay", replay});
    }
    if (prefs.widescreen) arguments.emplace_back("--fit-to-screen");
#ifdef SATURNLLR_GPU_VIDEO
    if (prefs.supersampling) {
        arguments.emplace_back("--supersampling");
        arguments.emplace_back(std::to_string(prefs.samples));
    }
    if (prefs.interpolation) {
        arguments.emplace_back("--interpolation-fps");
        arguments.emplace_back(std::to_string(prefs.target_fps));
    }
#endif
    if (prefs.diagnostics) {
        const fs::path recordings = profile / "diagnostics";
        const fs::path session = recordings / ("session-" + std::to_string(SDL_GetPerformanceCounter()));
        std::error_code error;
        fs::create_directories(recordings, error);
        if (!error && fs::create_directory(session, error)) {
            arguments.emplace_back("--record-diagnostic");
            arguments.emplace_back(session.u8string());
            arguments.emplace_back("--perf");
            arguments.emplace_back((session / "frame-timing.json").u8string());
        } else {
            std::fputs("Could not create the Sonic R diagnostics recording directory.\n", stderr);
        }
    }
    std::vector<char *> native;
    for (auto &argument : arguments) native.push_back(argument.data());
    native.push_back(nullptr);
    return saturn_runner_with_input((int)arguments.size(), native.data(), prefs.input_saved ? prefs.input : nullptr);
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
        return play_game(argv[0], prefs, battery, folder);

    SDL_SetMainReady();
    const bool pads_ready = SDL_InitSubSystem(SDL_INIT_GAMEPAD);
    recomp_launcher_set_preserve_sdl(pads_ready);
    if (pads_ready && !prefs.input_saved) {
        int count;
        SDL_JoystickID *ids = SDL_GetGamepads(&count);
        for (int i = 0; ids && i < count && i < SATURN_INPUT_PORTS; ++i)
            if (saturn_desktop_remember_gamepad(&prefs.input[i], ids[i]))
                prefs.input[i].source = SATURN_INPUT_GAMEPAD;
        SDL_free(ids);
    }

    RecompLauncherCSettings settings{};
    settings.window_scale = std::clamp(prefs.scale, 1, 8);
    settings.fullscreen = std::clamp(prefs.fullscreen, 0, 2);
    settings.volume = std::clamp(prefs.volume, 0, 100);
    settings.skip_launcher = prefs.skip_launcher != 0;
    std::snprintf(settings.bios_path, sizeof(settings.bios_path), "%s", prefs.bios.c_str());
    launcher_input(settings, prefs.input);
    RecompLauncherCSettings defaults = settings;
    SaturnDesktopInput input_defaults[SATURN_INPUT_PORTS];
    saturn_desktop_default_input(input_defaults);
    for (unsigned i = 0; i < SATURN_INPUT_PORTS; ++i) {
        std::copy_n(input_defaults[i].keys, SATURN_INPUT_BUTTONS, defaults.player_key_bind[i]);
        std::copy_n(input_defaults[i].pad, SATURN_INPUT_BUTTONS, defaults.player_pad_bind[i]);
        defaults.deadzone[i] = input_defaults[i].deadzone;
    }
    defaults.window_scale = 3;
    defaults.fullscreen = 0;
    defaults.volume = 100;
    defaults.skip_launcher = 0;

    RecompLauncherCModProvider mods{};
    mods.ctx = &prefs;
    mods.package_count = mod_count;
    mods.package_get = mod_package;
    mods.set_enabled = enable_mod_package;
    mods.feature_count = mod_count;
    mods.feature_get = mod_feature;
    mods.feature_enable = enable_mod_feature;
    mods.feature_option_get = mod_option;
    mods.feature_choice_get = mod_choice;
    mods.feature_set_option = mod_set_option;

    RecompLauncherCGameInfo game{};
    launcher_profile_apply("saturn", &game);
    game.name = "Sonic R";
    game.region = "North America";
    game.mods = &mods;
    game.settings_bindings = 1;
    game.default_settings = &defaults;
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
    recomp_launcher_set_preserve_sdl(0);
    if (result != RECOMP_LAUNCHER_RESULT_LAUNCH && result != RECOMP_LAUNCHER_RESULT_QUIT) {
        if (pads_ready) SDL_QuitSubSystem(SDL_INIT_GAMEPAD);
        std::fputs("The Sonic R launcher could not open.\n", stderr);
        return 2;
    }
    prefs.bios = settings.bios_path;
    if (result == RECOMP_LAUNCHER_RESULT_LAUNCH) prefs.disc = selected;
    save_input(prefs, settings);
    prefs.scale = settings.window_scale;
    prefs.fullscreen = settings.fullscreen;
    prefs.volume = settings.volume;
    prefs.skip_launcher = settings.skip_launcher != 0;
    if (!write_preferences(settings_path, prefs))
        std::fprintf(stderr, "Could not save Sonic R launcher settings at %s.\n", settings_path.c_str());
    if (result == RECOMP_LAUNCHER_RESULT_QUIT) {
        if (pads_ready) SDL_QuitSubSystem(SDL_INIT_GAMEPAD);
        return 0;
    }

    if (!ready_to_play(prefs)) {
        if (pads_ready) SDL_QuitSubSystem(SDL_INIT_GAMEPAD);
        std::fputs("Sonic R needs its verified Saturn BIOS and retail CUE before Play.\n", stderr);
        return 2;
    }
    return play_game(argv[0], prefs, battery, folder);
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
