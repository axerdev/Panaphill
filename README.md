# Panaphill 0.5.0

A playable early-Philicorda study. The sound is synthesized in real time. The studio, tilted keys and stompboxes are replaceable vector artwork.

![Panaphill editor](https://raw.githubusercontent.com/axerdev/Panaphill/6b7eba829d0c4bc4336f828d5e81976079083c7c/Panaphill.png?fbclid=PAT01DUAWM6wlleHRuA2FlbQIxMABwZG9mAnNydGMGYXBwX2lkDzU2NzA2NzM0MzM1MjQyNwABp3hCabXYh5jrMIryZ8ySRgz9GNJQcqoVz5DhJFrvy2l65903l5YKkxRgdvls_aem_dbBH7tahEDR41wr7eoggPg)

## First session

- **Windows x64** — Unzip the Windows package. Run Panaphill.exe for standalone playback. For Ableton Live, copy the complete Panaphill.vst3 folder to `C:\Program Files\Common Files\VST3\`, rescan VST3 and load Panaphill on a MIDI track.
- **Logic Pro** — Use the universal AU instrument. Quit Logic and copy Panaphill.component into `~/Library/Audio/Plug-Ins/Components/`. Open Logic, create a software instrument track and select AU Instruments > Panaphill > Panaphill > Stereo. Check Plug-in Manager if needed. The development package is ad hoc signed. For local testing, build from source if macOS requires a trusted distributor.
- **Other Mac hosts** — Place Panaphill.vst3 in `~/Library/Audio/Plug-Ins/VST3/`. The standalone app is also included in the Mac build target.
- **Manual** — MIDI 36 through 84 inclusive. Middle C is MIDI 60. The key numbers are the same in hosts that label the octaves differently. Play the on-screen keys by clicking or dragging. Velocity is deliberately ignored. CC11 shapes volume, CC1 adds vibrato, CC64 sustains, pitch bend covers +/-2 semitones.
- **Start with First Light.** Try Bare Contacts for dry external effects, Orange Crush for fuzz, Glass Cathedral for a long stereo tail, and One Finger Waltz to hear the chord contacts.

## Panel

Toggles light orange when selected. Drag knobs vertically. Shift-drag for precision, double-click for the default. The preset name opens both banks. Arrows step through 14 factory sounds. Edit any sound directly. Save writes a portable `.panaphill` XML file. Choose an existing file to update it. Import loads a copy into the user bank. Rename saves a user copy of a factory patch or renames a bank entry, moving the previous user file to the trash. The host stores a full snapshot independently of the files.

| Control | Result |
| --- | --- |
| 8', 4', 2' | Fundamental and its next two octaves |
| Vox 1 / 2 / 3 / 4 / 5 | Covered, bright, dedicated 2' fill, solo and mixture |
| Split / Chords | Bottom 17 keys get their own registration or fixed chords. Balance adjusts this section |
| VIB / REV | Common pitch vibrato and Reverbeo spring return |
| Settings | Fine tuning, oscillator spread, key contact and routing |
| Andaz | Switch on the pedal, then use Fuzz, Level and Tone |
| Vitalis | Select a mode from its display. Tap twice to set up to 2000 ms pre-delay. Hold latches the tail. Release Hold to feed in new notes |
| Output | Stereo, summed mono or separate dry left and spring right. The last option bypasses both pedals |
| Panic | Silence sustained notes and effect buffers |

The regular signal path runs from organ and swell through the spring mix, Andaz, Vitalis and master level. There is no amplifier or speaker cabinet stage. Place your preferred processing after Panaphill.

## Building

Use CMake 3.22+ and a C++17 compiler. The first configure downloads the pinned JUCE 8.0.6 archive. To use an existing source checkout instead, pass `-DJUCE_DIR=/path/to/JUCE` or set the JUCE_DIR environment variable for the Mac script. Review the [JUCE licensing options](https://juce.com/legal/juce-8-licence/) before distributing builds.

### Windows with Visual Studio 2022 and Desktop development with C++

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DPANAPHILL_HOST=ON
cmake --build build --config Release --target Panaphill_VST3 Panaphill_Standalone EngineTest CheckHost --parallel 4
ctest --test-dir build -C Release --output-on-failure
.\build\CheckHost_artefacts\Release\CheckHost.exe build\Panaphill_artefacts\Release\VST3\Panaphill.vst3 audition.wav
```

CheckHost expects a new output file. It instantiates the compiled instrument, checks parameter names and state recall, then renders four registrations as a 48 kHz stereo WAV.

### macOS with Xcode tools and CMake

```sh
bash build-mac.sh
```

The script builds a universal arm64 and x86_64 AUv2, VST3 and app, verifies both architectures, runs the engine tests and packages them in `build-mac/Panaphill-macOS-Universal.zip`. After installing the component, run `auval -v aumu Ph62 Pnph`. The manual GitHub Actions workflow runs that validator on its isolated Mac. These are development builds without Developer ID notarization. Test a saved Logic project on both architectures before a public release.

See [MODEL.md](MODEL.md) for circuit references, pin assignments and the limits of the sound model.
