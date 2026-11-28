# Sonic R Recomp

Sonic R is the first retail consumer of [saturnllr](../saturnllr).
This repository owns title identity and boot input preparation. The engine
owns the Saturn board, disc format handling and guest execution.

Use a local copy of the North American disc, MK-81800 V1.000. The input tool
expects the mixed-mode CUE with its data and audio tracks.

```sh
git submodule update --init --recursive
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF
cmake --build build --config Release --target sonic-r-inputs sh2_aot
sonic-r-inputs path/to/sonic-r.cue
```

For local development, `sonic-r-inputs path/to/sonic-r.cue --extract-boot build/boot`
reads the Initial Program from the system area and the first-read program from
the ISO 9660 extent. The destination must be a new directory. Keep disc images,
firmware and generated code outside Git.

The extraction command delegates bounded MODE1 export to the pinned engine.
Title admission remains shared with the launcher. Failed exports remove only
the newly created output files; existing destinations and source images remain
untouched.

For Windows x64 releases, `tools/package_windows.py` delegates staging to the
engine using `tools/release_windows.json`. Supply `--build-root`,
`--runtime-dir`, `--runtime-notice`, `--provenance`, `--stage`, and optionally
`--archive`. See `saturnllr/tools/release/README.md` for the exact build-record
contract. The recipe retains Sonic R's executable, cover, Saturn controller
artwork and complete launcher assets. It introduces no new runtime profile or
player setup requirements.

The shared `sh2-aot` tool accepts those images at guest bases `0x06002000`
and `0x06004000`. The original BIOS and Initial Program install the corresponding
bytes at runtime. The additional native overlays and sound driver come from the
running game, as described in the engine's catalog instructions.

When generating the MK-81800 V1.000 first-read function module with
`saturnllr/tools/function-inputs.py`, include `--follow-static` and pass
`--relative-jump-table 0x0602d6d2:10`,
`--relative-jump-table 0x0602c448:6`, and
`--relative-jump-table 0x060368bc:32`. These preserve the dispatch targets for
all racers and unlock states, including paths absent from the supplied
execution maps. Regenerate the module with the pinned engine's
`sh2-function-aot` to include the item draw-distance binding.

Configure `SATURNLLR_BIOS` and the engine's private catalog inputs for a strict
build. The `sonic-r-runtime` target builds the `sonic-r` executable. It runs
from the original firmware reset vector with the CUE mounted. Build with
`SATURNLLR_DESKTOP=ON` for a window, controller input, and the recomp-ui launcher.
Open `sonic-r` to select the original BIOS and CUE. Under **Mods → Presentation**,
**Adaptive Fit to Screen** is enabled by default. Turn it off for the original
4:3 viewport. Racer visibility follows the fitted viewport. Track pickups
draw farther at every aspect ratio. The controller area lets you assign a keyboard
or gamepad to each player and remap their controls. The launcher saves these
choices in the game profile.

GPU builds also offer **Frame Interpolation** and **Supersampling** in the
**Presentation** section of Mods. Frame Interpolation is off by default. It
offers targets up to 360 FPS and adds up to one field of display latency.
Supersampling starts at 2x and offers 4x, 8x, and 16x samples per pixel.
The window size is independent of the supersampled raster. The output rate
depends on the GPU and display.

```sh
cmake --build build --config Release --target sonic-r-runtime
build/saturnllr/sonic-r
build/saturnllr/sonic-r path/to/mpr-17933.bin --window --disc path/to/sonic-r.cue --battery sonic-r.battery
```

For a portable build, enable the engine's `SATURNLLR_SH2_INTERPRETER` and
`SATURNLLR_M68K_FALLBACK` options. For the optimized native build, start with
the strict catalog settings in a separate build directory and enable
`SATURNLLR_FRT_WAIT_HLE` and `SATURNLLR_INDEXED_NATIVE_DISPATCH`. The scheduler
parks the slave during its capture wait, and the dispatch index resolves the
compiled code against the live instruction word.

All profiles use the original disc and firmware through the pinned engine.

For automated captures, use `--frames N` in place of `--window`, with
`--capture-every` and `--audio`. Add `--frame-times path/to/frames.csv` to
compose every headless frame and record its elapsed time.

**Diagnostics** in recomp-ui's **Mods** page is on by default. Sessions in
the local game's `diagnostics/` directory contain controller polls, viewport
sizes, frame timing, and a copy of the starting Saturn battery. Keep the session
together and share it only with people who should receive that save data.

Replay with the original build, BIOS, and disc. Use the field number in
`viewport.csv` to capture a particular frame. The runner reads the copied
battery and leaves the profile alone. With `--capture-every`, use
`--capture-from` to start a sequence of captures at the field you want to inspect.

```sh
sonic-r path/to/mpr-17933.bin --frames 3720 --disc path/to/sonic-r.cue --replay-diagnostic path/to/session --frame race.ppm
```

For private QA, build with `SONIC_R_ASSISTED_QA=ON` and `SONIC_R_RECOMP_UI=OFF`.
This builds `sonic-r-qa`. `tools/qa_courses.py` uses a fresh output directory
for captures and battery data. `--assisted` moves the player to a final-lap
approach, or to the live runners in Tag. `--rival` seeds the qualifying token
count and shortens the challenge race. `--ending` takes the exit from Radiant
Emerald's results screen and requires an isolated unlock seed. The game handles
collisions, finish placement, and progression on these routes.
`--character super-sonic` forces the racer in an isolated race setup. Use
`--record-misses` with a build configured with `SATURNLLR_SH2_DIAGNOSTIC_FALLBACK`
to log any live instruction that lacks compiled code.
