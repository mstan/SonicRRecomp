# Sonic R Recomp

Sonic R is the first retail consumer of [saturnllr](../saturnllr).
This repository owns title identity and boot input preparation. The engine
owns the Saturn board, disc format handling and guest execution.

Use a local copy of the North American disc, MK-81800 V1.000. The input tool
expects the mixed-mode CUE with its data and audio tracks.

```sh
git -c protocol.file.allow=always submodule update --init --recursive
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF
cmake --build build --config Release --target sonic-r-inputs sh2_aot
sonic-r-inputs path/to/sonic-r.cue
```

For local development, `sonic-r-inputs path/to/sonic-r.cue --extract-boot build/boot`
reads the Initial Program from the system area and the first-read program from
the ISO 9660 extent. The destination must be a new directory. Keep disc images,
firmware and generated code outside Git.

The shared `sh2-aot` tool accepts those images at guest bases `0x06002000`
and `0x06004000`, respectively. These catalogs are inputs to the native
handoff once the original BIOS reaches it.

The engine is in firmware bring-up. The consumer currently verifies and
prepares the owned inputs for the future retail boot path.
