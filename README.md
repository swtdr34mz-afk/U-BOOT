# U-BOOT

A polyrhythmic subharmonic synthesizer plugin: two VCOs, each with two subharmonic oscillators, two 4-step
sequencers driven by four rhythm generators, a ladder filter, two envelopes and a 32-point patch bay with cables.
VST3 / AU / LV2 / CLAP / Standalone for Windows, Mac and Linux.

Download and manual: https://swtdr34mz-afk.github.io

![U-BOOT](docs/panel.png)

Build: `cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build --config Release`
Tests (the engine alone): `cmake -S tests -B build-tests && cmake --build build-tests && build-tests/engine_tests`
