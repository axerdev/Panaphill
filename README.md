# Panaphill 1.0.0

**A four-octave combo organ for Logic Pro, VST3 hosts and standalone playing.** Panaphill recreates the sound of the early Philips Philicorda with twelve oscillators, octave dividers and five mixable voices. Play it dry, add the organ's Reverbeo spring sound, or send it through Andaz Fuzz and Vitalis Stereo Reverb.

[Download v1.0.0](https://github.com/axerdev/Panaphill/releases/tag/v1.0.0) · [Player and developer guide](GUIDE.md) · [How the organ works](MODEL.md)

![Panaphill with the 49-key organ, Andaz Fuzz and Vitalis Stereo Reverb](Panaphill.png)

## Choose your download

| Computer | Installer | Formats |
| --- | --- | --- |
| Windows 10 or 11, x64 | [Windows Setup](https://github.com/axerdev/Panaphill/releases/download/v1.0.0/Panaphill-1.0.0-Windows-x64-Setup.exe) | VST3, standalone |
| Intel Mac, macOS 10.14 Mojave or later | [Universal Mac package](https://github.com/axerdev/Panaphill/releases/download/v1.0.0/Panaphill-1.0.0-macOS-Universal.pkg) | AU, VST3, standalone |
| Apple Silicon, macOS 11 or later | [Universal Mac package](https://github.com/axerdev/Panaphill/releases/download/v1.0.0/Panaphill-1.0.0-macOS-Universal.pkg) | AU, VST3, standalone |

These are deployment targets. The Intel build targets Mojave and Catalina as well as newer macOS releases. It hasn't been tested on a physical Mojave Mac. Earlier macOS 10 releases are unsupported.

**Before installing**, close the standalone app and your DAW. If you installed a preview by hand, move any duplicate user-level copies of Panaphill outside your plug-in folders. Back up your presets first. The Windows installer is unsigned and the Mac package lacks Apple notarization. Your system may warn or block installation. The release includes manual ZIPs, source and SHA-256 checksums.

### Windows

Run **Panaphill Setup** and approve the installation if you trust the download. Open Panaphill from the Start menu or rescan VST3 instruments in your DAW. For manual installation, copy the entire `Panaphill.vst3` folder into `C:\Program Files\Common Files\VST3\`. The standalone executable also runs from the extracted ZIP.

### Mac and Logic Pro

Open the **Universal Mac package** and follow Installer. Both Mac architectures use the same download. For manual installation, copy each bundle to its destination.

| Bundle | Destination |
| --- | --- |
| `Panaphill.component` | `/Library/Audio/Plug-Ins/Components/` |
| `Panaphill.vst3` | `/Library/Audio/Plug-Ins/VST3/` |
| `Panaphill.app` | `/Applications/` |

In Logic, create a **Software Instrument** track. Open its instrument slot and choose **AU Instruments → TULQ AUDIO → Panaphill → Stereo**. If the instrument is missing, find Panaphill in Plug-in Manager and choose **Reset & Rescan Selection**. Check for an older component in `~/Library/Audio/Plug-Ins/Components/` if validation fails.

## Play your first sound

1. Load **First Light**. Click the wooden lid for a larger keyboard. Play MIDI notes 36–84 or drag across the keys.
2. Hold a chord. Press the lower **4′** button to add the next octave, then try **2′**. Use the upper buttons to switch them off.
3. Turn on **Vibrato** and **Reverbeo**. Drag their dials vertically to change the depth and spring level. Hold Shift for fine adjustments.
4. Click the metal switch on **Andaz** for fuzz. On **Vitalis**, enable the right switch, select a mode, then hold the left switch to freeze the reverb tail.
5. Click **Save** and give the sound a name. Click the preset name to search, audition or favorite sounds. **Import** adds a shared `.panaphill` file to your bank.

| Try this preset | Listen for |
| --- | --- |
| Bare Contacts | Dry organ for an external amp or effects chain |
| One Finger Waltz | Chords triggered by the lowest 17 keys |
| Orange Crush | Andaz Fuzz on the organ |
| Glass Cathedral | A long stereo reverb tail |
| Slow Glass | An envelope that swells into each note |
| Clockwork Pipes | Pulsing eighth notes |

### Shape and control the organ

**Advanced** switches between the AG7400 and AG7500 voicings. Adjust the per-key ADSR envelope or sync LFO 2 to the host. Route either source to level, tone, pitch or spring. Double-click an amount to reset it.

**MIDI Learn** is available by right-clicking a knob or the master fader. Select MIDI Learn and move your controller. Mappings stay with the DAW project when you change sounds. CC1 adds vibrato, CC11 controls expression and CC64 holds notes.

**Output** offers stereo, mono and separate dry left / spring right channels. That last setting bypasses both pedals. Choose Stereo if your pedals appear silent. Panaphill leaves amp and cabinet processing to your own effects.

## Project

Baráth Milán “Miltiádész” made Panaphill for Beke István “Bex”, inspired by the Philicorda heard in Ivan & The Parazol. Open **Info → About** for the story behind the instrument.

See the [build instructions](GUIDE.md#building) for Windows and macOS, the [model notes](MODEL.md) for historical details, and the [Roboto license](Roboto-LICENSE.txt) for the embedded typeface. When [reporting an issue](https://github.com/axerdev/Panaphill/issues), include your operating system, CPU, host version, plug-in format and steps to reproduce it.
