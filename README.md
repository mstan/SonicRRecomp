# Sonic R Recompiled

Play the original Sega Saturn version of *Sonic R* on Windows, with adaptive
widescreen and controller support. Race the original courses, find their
shortcuts and unlock the original cast.

**[Download](https://github.com/mstan/SonicRRecomp/releases/latest)** · [Getting started](#getting-started) · [Widescreen](#widescreen) · [Features](#features)

<p align="center">
  <img src="docs/screenshots/aspect-16x9.png" width="960" alt="Sonic racing alongside Tails, Knuckles and Eggman on Resort Island in 16:9">
  <br><em>Resort Island in 16:9.</em>
</p>

## Widescreen

See more of the track. **Fit to screen** is on by default and follows your
window's shape. You can also choose **16:9**, **21:9** or **32:9** in the
launcher's **Mods** page. Turn **Widescreen** off for the original **4:3** view.

<p align="center">
  <img src="docs/screenshots/aspect-21x9.png" width="1000" alt="The same Resort Island race in 21:9, showing more of the scenery on both sides">
  <br><em>21:9</em>
</p>

<table>
  <tr>
    <td width="43%" align="center">
      <img src="docs/screenshots/aspect-4x3.png" width="380" alt="The same Resort Island race in the original 4:3 view">
      <br><em>Original 4:3</em>
    </td>
    <td width="57%" align="center">
      <img src="docs/screenshots/aspect-16x9.png" width="510" alt="The same Resort Island race in 16:9">
      <br><em>16:9</em>
    </td>
  </tr>
</table>

## Features

The original game, with display and input options in the launcher:

| Feature | What it does | Default |
|---|---|:---:|
| **Widescreen** | Fit to screen, 16:9, 21:9 or 32:9, with the original 4:3 view available. | On (Fit) |
| **Supersampling** | Smooths edges in the rendered picture. | On |
| **Frame Interpolation** | Adds presentation frames for smoother motion. | Off |
| **Diagnostics** | Records inputs and session details to help reproduce problems. | On |

Choose these options in **Mods**. Assign controllers and remap controller or
keyboard buttons in the controller settings. Your choices are remembered.

## Getting started

1. [Download the Windows x64 ZIP](https://github.com/mstan/SonicRRecomp/releases/latest)
   and extract the complete archive.
2. Open **`sonic-r.exe`**.
3. Select your own **Sonic R (USA, Brazil)** Saturn disc image and supported
   **North American Saturn BIOS (MPR-17933)** in the launcher.
4. Set up your controller, choose your display options in **Mods**, then press
   **Play**.

Use the original **CUE/BIN** disc image. Keep all of its BIN tracks beside the
CUE file so the game's music is available. The launcher remembers your files,
and your original images stay unchanged. Game and BIOS images are not included.

In-game saves and launcher settings are kept in your player profile.

## Credits

- Built with [saturnllr](https://github.com/mstan/saturnllr) and
  [recomp-ui](https://github.com/RetroPortingToolKit/recomp-ui).
- *Sonic R* and its characters belong to SEGA. This is an unofficial fan
  project; you supply the original game and BIOS.

<details>
<summary>Building from source and developer notes</summary>

Clone recursively, or initialize the pinned dependencies:

```sh
git submodule update --init --recursive
python saturnllr/tools/build_title.py --title-root . --disc "path/to/Sonic R.cue" --bios path/to/mpr-17933.bin --build path/to/build --profile release
```

Windows source builds use Python, MinGW GCC/G++, CMake, Ninja, SDL3 and the
Windows SDK shader compiler. Generated inputs and code stay in the build
directory. The engine also owns release packaging; see its
[build and packaging instructions](https://github.com/mstan/saturnllr#build-a-title).

The supported disc is the North American **MK-81800 V1.000** mixed-mode edition.
`title.json` declares its identity and original-derived program spans. This
repository supplies the title's artwork and hook bodies; the shared engine
provides the launcher, runtime and build pipeline.

</details>

## License

For this project's code covered by the [PolyForm Noncommercial License](LICENSE),
[PERMISSIONS.md](PERMISSIONS.md) grants standing permission for voluntary
donations, sponsorships, and advertising revenue, including support for broader
development initiatives. Payment must not buy access to the software, games
built with it, or their updates, features, or game content, including early access.

Matthew Stanley has authority from the relevant copyright holders to grant
these permissions for the project's PolyForm-covered code. Third-party
components and code explicitly licensed under other terms retain those terms.
