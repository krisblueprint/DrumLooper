# DrumLooper

A drum looper plugin (VST3) with its own tempo and about 10 channels, each with a sample you load yourself.

This is a VST3 plugin that was generated entirely by AI. Any resemblance to other existing plugins or pedals is purely coincidental.

View a demo here: https://youtu.be/FZvhZNlLkHA

## Features

- Own tempo, set inside the plugin.
- About 10 channels, each with a loadable sample.
- Built-in kick, tom and snare sounds on the first channels, generated in code (no sample files needed).

## Building

Requirements: Windows, Visual Studio with the C++ workload, CMake, and an internet connection (JUCE 8 is downloaded by CMake).

    cmake -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --config Release

The VST3 ends up under `build/DrumLooper_artefacts/.../VST3/`. Copy it to your VST3 folder.
The project can also be opened directly as a CMake project in Visual Studio.

## License

Released under the MIT License, see [LICENSE](LICENSE). Third-party components and their licenses are listed in [NOTICE](NOTICE).
