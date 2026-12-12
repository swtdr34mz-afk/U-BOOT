# U-BOOT

A parallel generative synthesizer plugin in the spirit of the Moog Labyrinth: two oscillators, a wave folder and a
filter side by side, two mutating shift-register sequencers and a 32-point patch bay with cables.
VST3 / AU / LV2 / CLAP / Standalone for Windows, Mac and Linux.

Download and manual: https://swtdr34mz-afk.github.io

![U-BOOT](docs/panel.png)

Build: `cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build --config Release`
Tests (the engine alone): `cmake -S tests -B build-tests && cmake --build build-tests && build-tests/engine_tests`

Unofficial and independent - not affiliated with Moog Music. Labyrinth is their product.
