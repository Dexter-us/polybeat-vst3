# Polybeat VST3

Polybeat is a native VST3 polyrhythm drum sequencer based on the GPL-3.0 Polybeat browser project.
The VST3 manufacturer metadata and plugin faceplate identify the manufacturer as **Dexter U.S.**

## First version

- Five independent drum lanes using the original Kick, Snare, Hi-hat, Conga, and Cowbell samples.
- Each lane's 1–16 division setting controls its grid size and timing across a four-beat bar.
- Toggle any displayed division cell on or off; the playhead follows each lane's own rhythm.
- Choose Internal tempo (30–300 BPM) or Follow DAW. Follow DAW reads the host tempo, beat position, and transport; it is optional.
- Load a custom WAV or AIFF sample for any lane. Samples up to 60 seconds are supported and their paths are saved with the plugin state.
- The About panel credits original Polybeat creator Pablo Gaeta and links to both the browser project and public VST3 source.
- The editor can be resized proportionally and restores its last size from the plugin state.
- Audio output only. The plugin does not emit MIDI.
- Internal tempo uses the plugin's Start/Stop control. Follow DAW starts and stops with the host transport.

## Build

The build downloads JUCE 9.0.7 with CMake FetchContent. A C++17 compiler, CMake 3.22+, Git, and the platform's native GUI/audio build tools are required.

### Windows x64

Build on Windows with Visual Studio 2022 (the **Desktop development with C++** workload), its Windows SDK, CMake 3.22+, and Git. Run these commands from the plugin source directory (`plugins/polybeat-vst3` in this workspace; the repository root in a standalone clone):

```powershell
cmake -S . -B build/windows -G "Visual Studio 17 2022" -A x64
cmake --build build/windows --config Release --target Polybeat_VST3
```

The VST3 bundle will be at `build/windows/Polybeat_artefacts/Release/VST3/Polybeat.vst3/`. Install the whole `.vst3` folder in `C:\Program Files\Common Files\VST3\` (or the VST3 location used by your DAW), then rescan plugins.

VSTHost 1.58 x64 is a suitable test host; its manual documents VST3 support and host BPM/transport information. In VSTHost, set the engine BPM and enable its Wave Player **Player Sync** when you want Follow DAW to use host tempo and transport. Internal mode uses Polybeat's own BPM and Start/Stop controls instead.

This workspace runs Linux and does not include a Windows cross-compiler, so it cannot produce the Windows binary here. The commands above build it with Microsoft's native toolchain.

### GitHub Actions

The public repository builds a Windows x64 VST3 on pushes, pull requests, and manual runs. Each successful run uploads `Polybeat-Windows-x64-VST3` as a downloadable artifact; the built binary is not committed to the source repository.

### Linux

Run these commands from the plugin source directory:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target Polybeat_VST3
```

The generated bundle is in `build/Polybeat_artefacts/Release/VST3/`. On Linux, a common host scan location is `~/.vst3/`.

### macOS

Build on macOS with Xcode command-line tools, CMake 3.22+, and Git. Use the native toolchain to generate a macOS VST3 bundle.

## Notes

- The sequencer assumes a four-beat bar. Each lane divides it into 1–16 equal slots, displays that number of cells, and triggers enabled cells at the matching division interval.
- Custom samples are WAV or AIFF and are limited to 60 seconds. The custom sample path is stored in the project state, so keep the file available at that path when reopening a session.
- The source project and included original sample assets are distributed under GPL-3.0; see `LICENSE`.
- Build each platform's VST3 bundle with that platform's native toolchain.
