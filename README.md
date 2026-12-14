# Panaphill 0.6.0 preview

A playable early-Philicorda study. The sound is synthesized in real time. The organ, Andaz Fuzz and Vitalis Stereo Reverb use layered Blender Cycles renders. The animated editor works without a 3D engine or external image files.

![Panaphill editor](https://raw.githubusercontent.com/axerdev/Panaphill/6b7eba829d0c4bc4336f828d5e81976079083c7c/Panaphill.png?fbclid=PAT01DUAWM6wlleHRuA2FlbQIxMABwZG9mAnNydGMGYXBwX2lkDzU2NzA2NzM0MzM1MjQyNwABp3hCabXYh5jrMIryZ8ySRgz9GNJQcqoVz5DhJFrvy2l65903l5YKkxRgdvls_aem_dbBH7tahEDR41wr7eoggPg)

## First session

- **Windows x64** — Unzip the Windows package. Run Panaphill.exe for standalone playback. For Ableton Live, copy the complete Panaphill.vst3 folder to `C:\Program Files\Common Files\VST3`, rescan VST3 and load Panaphill on a MIDI track.
- **Logic Pro** — Use the universal AU instrument. Quit Logic and copy Panaphill.component into `~/Library/Audio/Plug-Ins/Components/`. Open Logic, create a software instrument track and select AU Instruments > Panaphill > Panaphill > Stereo. Check Plug-in Manager if needed. The development package is ad hoc signed. For local testing, build from source if macOS requires a trusted distributor.
- **Other Mac hosts** — Place Panaphill.vst3 in `~/Library/Audio/Plug-Ins/VST3/`. The standalone app is also included in the Mac build target.
- **Manual** — MIDI 36 through 84 inclusive. Middle C is MIDI 60. The key numbers are the same in hosts that label the octaves differently. Play the on-screen keys by clicking or dragging. Velocity is deliberately ignored. CC11 shapes volume, CC1 adds vibrato, CC64 sustains, pitch bend covers +/-2 semitones.
- **Start with First Light.** Try Bare Contacts for dry external effects, Orange Crush for fuzz, Glass Cathedral for a long stereo tail, and One Finger Waltz to hear the chord contacts.

## Panel

The instrument and pedals use their own colors. The preset and output strips, menus and dialogs use grayscale except for the stereo meter. Its green segments turn to yellow at -12 dBFS and red at -3 dBFS. Drag knobs vertically and drag the master fader horizontally. Shift-drag for precision or double-click to reset. The meters show stereo output peaks in dBFS.

### Advanced

Click **Advanced** to bring up the registration and modulation panel. You can play the enlarged keyboard while editing. Click Advanced again to return to the pedals.

![Clockwork Pipes in the Advanced view](Advanced.png)

- **AG7400** keeps the original Panaphill sound for existing projects. **AG7500** crossfades to a separate five-filter registration with brighter upper couplers. The same 8', 4', 2' and Vox I–V controls work on both panels. Vox III draws its own 2' signal. See [model notes](MODEL.md) for historical limits.
- **Amp Gate** uses the original organ contacts. Turn an envelope knob or select **Amp ADSR** to shape each key separately. A controls attack, D decay, S sustain level and R release. Sustain pedal holds the envelope until pedal-up. The extra envelope destinations follow the strongest key envelope even in Gate mode.
- **LFO 2** runs independently of the original vibrato. Choose a waveform and Free for Hz or a beat division to follow host tempo. 1/8 T means eighth-note triplets. The fallback tempo is 120 BPM. Turning Rate returns to Free.
- **Destinations** let each source control two of Level, Tone, Pitch and Spring. Choose a target and turn its amount knob away from zero. Negative values reverse the effect. Pitch spans one semitone per route at full depth. Enable Reverbeo to hear Spring. Double-click an amount to reset it.
- Try **Slow Glass** for a soft attack or **Clockwork Pipes** for a pulsing eighth-note rhythm.

### MIDI Learn

Right-click a knob or master fader, choose **MIDI LEARN**, then move a hardware controller. Right-click again to see its CC or choose **REMOVE ASSIGNMENT**. Cancel stops listening. A controller moves one parameter at a time on any MIDI channel. A new assignment replaces the previous one. CC64 and CC120–127 stay reserved. Learning CC1 or CC11 overrides its usual function until removed. For the physical Selector dial, the two halves of the CC range select stereo and mono.

Mappings belong to the plugin instance and are restored with the DAW project. Sound presets store the model and modulation settings separately so selecting another preset leaves your mappings intact. The host must pass MIDI CC messages to the instrument.

### Panaphill keyboard

Click the wooden lid for a larger playable view. Escape, the X or a click outside returns to the studio. Play chords from MIDI, or click and slide across the keys. Each key follows its physical press and release even while CC64 sustains the sound.

- Press a lower button to engage a stop and the upper button to disengage it. Click the label between them to toggle. The red button mutes the instrument with a short fade and switches off the lamp.
- Turn the six dials by dragging or scrolling. Reverbeo controls spring level, Vibrato controls depth, and Vox-chord selects Organ, Split or Chords. Volume sets swell. Balance applies in Split and Chords. The vibrato rate lives in Settings.
- The original selector mixed in an external source. This instrument has no audio input, so positions 1 and 2 select Stereo and Mono. Select separate dry and spring stems from Output. The selector parks midway when printing stems.
- Click a stepped dial to advance. Shift-drag continuous controls for precision and double-click to reset them. Older presets open with power on.
- The faceplate reproduces the photographed six-knob 750 series. The printed chord at MIDI 49 is C#dim. Panaphill retains its previous B9 registration at that position for saved-session compatibility.

The eight PNGs in `Art/Console` are embedded for Windows and macOS. To regenerate from the approved scene, render to a fresh directory. The script reuses existing frames.

```sh
blender --background --factory-startup --disable-autoexec Philicorda-Phuliups.blend --threads 6 --python-exit-code 1 --python Tools/render_console.py -- build-console
```

### Andaz Fuzz

Click the painted logo to zoom in. Click outside the pedal, click the X or press Escape to return. The amber lamp lights when the effect is enabled. Both views use the same automatable parameters. Dry / Spring routing bypasses the pedals.

The six PNGs in `Art/Andaz` are embedded at build time. To regenerate from the original artist-supplied model, use Blender 5.2 and Python with Pillow. Use a fresh scratch directory when changing the model, camera or lights. Completed frames are reused when resuming the same render.

```sh
blender --background --factory-startup --disable-autoexec Andaz-Fuzz.blend --threads 6 --python-exit-code 1 --python Tools/render_andaz.py -- build-art
python Tools/pack_andaz.py build-art
```

The render script adds the footswitch and lamp in memory. The pressed plate captures the cap travelling 2.45 mm into its bezel. The lamp indicates whether the pedal is engaged. It does not save the Blender scene. Each dial has 128 separate views in a 16 by 8 sheet. The original model is not required to compile or run the plug-in.

### Vitalis Stereo Reverb

Click the Vitalis logo for a close-up. Press Escape, click the X or click outside to return. Both views support vertical drag, the scroll wheel, Shift for fine adjustment and double-click to reset. The white Mode knob steps through eight sounds. You can also click a printed mode name. An amber lamp marks the selection.

- Press the right switch to toggle reverb. The red Status lamp shows when Vitalis is in the signal path. Dry / Spring routing bypasses both pedals.
- Tap the left switch twice within two seconds to set pre-delay. Hold it for 350 ms to freeze the tail until release. Click the Beat lamp to latch or release Infinite.
- Beat flashes on taps and stays lit during Infinite. When active, pre-delays of 350 ms or longer also pulse at the delay interval.
- Click the PUSH PRESET lettering or the green Preset row to open the Panaphill browser. The green lamp shows that the six dial settings match the selected preset.

The nine PNGs in `Art/Vitalis` are embedded in every format. To rebuild them from Vitalis-Reverb.blend, use a fresh folder with Blender 5.2, Pycairo and Pillow. The print pass adjusts the clearance above Mode for the angled camera. The Blender scene on disk remains unchanged.

```sh
python Tools/vitalis_print.py build-vitalis
blender --background --factory-startup --disable-autoexec Vitalis-Reverb.blend --threads 6 --python-exit-code 1 --python Tools/render_vitalis.py -- build-vitalis
python Tools/pack_vitalis.py build-vitalis
```

### Preset browser

Click the preset name. Type to filter by name, manual, enabled effects or Vitalis mode. Use the up and down arrows to audition, Enter to load and close, or Escape to close. Click once to audition, twice to load and close. Click Tags to select a category. Click a star to mark a favorite and Favorites to filter the list. The toolbar arrows step through all 16 factory sounds and the user bank.

Save writes a portable `.panaphill` file to the user bank. Enter a new name to save a copy. Factory sounds stay intact. Import copies external files to the bank. Use the three dots to open the preset folder for sharing. Rename and Delete apply to user files only. Deletion requires confirmation and moves the file to the trash. Your host stores the sound in the project independently of the files.

The plug-in embeds Roboto Black (weight 900). See [Roboto-LICENSE.txt](Roboto-LICENSE.txt). System file pickers use the native OS appearance.

| Control | Result |
| --- | --- |
| 8', 4', 2' | Fundamental and its next two octaves |
| Vox 1 / 2 / 3 / 4 / 5 | Covered, bright, dedicated 2' fill, solo and mixture |
| Split / Chords | Bottom 17 keys get their own registration or fixed chords. Balance adjusts this section |
| VIB / REV | Common pitch vibrato and Reverbeo spring return |
| Settings | Fine tuning, oscillator spread, key contact, vibrato rate and routing |
| Andaz | Click the metal switch to enable the pedal. Drag Fuzz (left), Tone (right) or Level (centre). |
| Vitalis | Drag Mode or click a mode name. Tap twice for pre-delay. Hold the left switch for Infinite or click Beat to latch. The right switch toggles bypass. |
| Output | Stereo, summed mono or separate dry left and spring right. The last option bypasses both pedals |
| Panic | Silence sustained notes and effect buffers |

The regular signal path runs from organ and swell through the spring mix, Andaz, Vitalis and master level. There is no amplifier or speaker cabinet stage. Place your preferred processing after Panaphill.

## Building

Use CMake 3.22+ and a C++17 compiler. The first configure downloads the pinned JUCE 8.0.6 archive. To use an existing source checkout instead, pass `-DJUCE_DIR=/path/to/JUCE` or set the JUCE_DIR environment variable for the Mac script. Review the [JUCE licensing options](https://juce.com/legal/juce-8-licence/) before distributing builds.

### Windows with Visual Studio 2022 and Desktop development with C++

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DPANAPHILL_HOST=ON
cmake --build build --config Release --target Panaphill_VST3 Panaphill_Standalone EngineTest CheckHost ConsoleTest --parallel 4
ctest --test-dir build -C Release --output-on-failure
.\build\CheckHost_artefacts\Release\CheckHost.exe build\Panaphill_artefacts\Release\VST3\Panaphill.vst3 audition.wav
```

ConsoleTest exercises mouse and MIDI input, zoom, state and automation in the editor. CheckHost expects a new output file. It instantiates the compiled instrument, checks parameter names and state recall, then renders six registrations as a 48 kHz stereo WAV.

### macOS with Xcode tools and CMake

```sh
bash build-mac.sh
```

The script builds a universal arm64 and x86_64 AUv2, VST3 and app, verifies both architectures, runs the engine tests and packages them in `build-mac/Panaphill-macOS-Universal.zip`. After installing the component, run `auval -v aumu Ph62 Pnph`. The manual GitHub Actions workflow runs that validator for native Apple Silicon and Intel under Rosetta. The Intel build targets macOS 10.14, the arm64 build targets macOS 11. These are development builds without Developer ID notarization. Test a saved Logic project on both architectures before a public release.

See [MODEL.md](MODEL.md) for circuit references, pin assignments and the limits of the sound model.
