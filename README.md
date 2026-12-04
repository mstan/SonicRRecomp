# Sonic R Recomp

Sonic R uses the shared Saturn engine and recomp-ui. This repository contains
the game's identity, cover and hook bodies. The engine owns startup, settings,
controllers, Mods, input preparation, builds and packaging.

Open Sonic R, select the original North American MK-81800 V1.000 mixed-mode
CUE with its tracks and the MPR-17933 BIOS, then choose Play. These choices
are remembered. The application reads the original images without modifying
them; no extracted game files or asset packs are required.

Widescreen is enabled under Mods with Fit to screen. Its picture choices also
include 16:9, 21:9 and 32:9; turning it off restores the native picture.
Frame Interpolation and Supersampling remain optional presentation mods.
Diagnostics records gameplay and controller input by default and remembers
the player's choice. The controller page assigns and remaps each player.

For a source build, initialize submodules recursively and use the engine entry:

```sh
python saturnllr/tools/build_title.py --title-root . --disc "path/to/Sonic R.cue" --bios path/to/mpr-17933.bin --build path/to/build --profile quick
```

Windows uses MinGW GCC/G++, CMake, Ninja, SDL3 and the Windows SDK shader
compiler. Submit substantial work through the shared build queue. All generated
inputs and code stay in the build tree. `title.json` declares the disc identity,
original-derived program spans and loader transitions; it contains no pipeline.
The BIOS remains necessary for firmware services used by the original game.

The engine's `tools/package_title.py` builds the optimized release profile from
clean default-branch source and stages only compiled code, launcher artwork,
runtime libraries and notices. See the engine README for the command and build
profiles. Source builds use the original images; player packages never contain
disc or BIOS images.
