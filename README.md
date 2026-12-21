# CHOPPER

Free loop chopper by Dani Koenig. macOS (Apple Silicon), VST3, Audio Unit, CLAP and Standalone.

CHOPPER is the fusion of [CHOP](https://github.com/danikoenig/Chop) and [Grinder](https://github.com/danikoenig/Grinder): drop in a loop, it is cut into up to 16 slices, and a 16-step sequencer plays them in a new order. Every step is a channel strip with slice, on / mute, octave, color, delay, room, gain, pitch and volume. CHOP IT makes new patterns from the loop, a kick generator with 6 patterns gives the pulse, and the result goes into your DAW by drag and drop, with or without the kick.

**Download:** [Releases](https://github.com/danikoenig/chopper/releases) – `Chopper-Installer.pkg` (signed and notarized).
Manuals: `Chopper-Manual-EN.pdf`, `Chopper-Manual-DE.pdf`. See `INSTALL.txt` for details.

## Build

```
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target Chopper_VST3 Chopper_AU Chopper_CLAP Chopper_Standalone
```

JUCE 8.0.4 and clap-juce-extensions are fetched automatically.
