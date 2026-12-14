# Engineering notes for Panaphill 0.1

## Which instrument?

The target is the early valve and neon sound. The [Dutch Philicorda archive](https://philicorda.nl/Wiki/) dates the AG7400 prototype to 1961 and the AG7500 home models to early 1963. I could not establish a unique production specification for 1962. This build follows the documented early AG7500 family and borrows the three manual modes associated with the prototype. The instrument in the layout sketch is a visual reference only.

The primary technical source is [Funk-Technik 7/1964, pp. 218–220, figures 2 and 4–7](https://www.worldradiohistory.com/INTERNATIONAL/Funktechnik/60s/Funktechnik-1964-07.pdf#page=14). The block diagram, gas-diode charging circuit and synchronization explanation inform the software signal path. The [service manual index](https://www.peel.dk/Archive/Philips/) separately lists the AG7500, its /22 variant and the AG7600 amplifier. The old service scans have not been traced component by component.

## Registration profiles in 0.6.0

AG7400 is a compatibility name for the existing Panaphill voicing, including its five original software filter paths. The [Swiss Museum and Center for Electronic Music](https://www.smemmusic.ch/de/node/877) describes a three-stop 1961 prototype and a five-timbre production model introduced in 1963. Both software profiles share the photographed console and the saved registration so switching models preserves playing setup.

AG7500 has an independent filter bank with two mellow and bright low-pass paths, a high-passed 2-foot fill, a solo formant pair and a mixture pair. The roles follow [Funkschau 1/1966](https://www.worldradiohistory.com/INTERNATIONAL/Funkschau/1966/Funkschau-1966-01.pdf#page=41). Filter frequencies, Q and mix levels are design estimates. Both banks process continuously to avoid switching transients.

The modulation panel takes inspiration from [Jun-6 V section 3.2.5](https://dl.arturia.net/products/jun-6-v/manual/jun-6-v_Manual_1_6_1_EN.pdf#page=23). ADSR, dual routing, host clock and MIDI Learn are software extensions.

## From circuit to signal

| Historical feature | Implementation in Engine.h and Effects.h |
| --- | --- |
| Twelve continuously running Hartley triode masters | Twelve pitch-class phase accumulators. The model stores phase at the lowest divided frequency and derives all upper taps by powers of two. A note never restarts the oscillator |
| Synchronized gas discharge ramps | A curved, zero-mean charging ramp with anti-aliased resets. Each octave shares its parent phase. Seven C taps and six taps for each of the other eleven notes yield 73 pitches from 65.4 to 4186 Hz |
| Key contacts | 49 gates with short attack and release. A decaying noise burst approximates the switching transient. No velocity scaling |
| Three couplers | Four octaves starting at MIDI 36. 4' and 2' add 12 and 24 semitones. Vox 3 also takes its own 2' feed |
| Five filter paths | Vox 1 and 2 are low-pass at 570 and 1760 Hz. Vox 3 is a 1650 Hz high-pass. Vox 4 uses 770 and 1260 Hz formants. Vox 5 uses 2350 and 3580 Hz. These are initial tuning choices, not measured breakpoints |
| Split between E and F | MIDI 36–52 use a fixed low-pass registration with 4' and 2' taps. The upper 32 keys retain their tabs |
| Vibrato and swell | 6 Hz common frequency modulation at default. CC11 changes amplitude smoothly like a pedal. Rate, depth, contact strength and spread are adjustable extensions |
| AG7600 spring return | Two coupled delay loops, dispersive all-pass stages and frequency-dependent losses. Nominal feedback decay is two seconds. Dry and spring can be recorded separately. Amplifier and loudspeaker response are omitted |

### Components and pin identification

The [AG7500 inventory](https://www.radiomuseum.org/r/philips_philicorda_ag7500.html?language_id=2) lists eight ECC83 dual triodes, ECL82, EZ80, ZZ1000 and the gas tubes Z70U and ZA1001. Its listing counts three Z70U and seventy ZA1001. This is a valve and gas-discharge reference. Assigning a later transistor divider pinout to it would be misleading.

- [ECC83 / 12AX7 base diagram, p. 2](https://frank.pocnet.net/sheets/084/e/ECC83.pdf#page=2) gives anodes 1 and 6, grids 2 and 7, cathodes 3 and 8, heater ends 4 and 5, heater centre tap 9.
- The [Fuzz Face schematic in the virtual analog research paper](https://re.public.polimi.it/retrieve/4a5df4ec-4ef9-46a0-b989-17241e5ccf5c/Explicit_Modeling_of_Audio_Circuits_with_Multiple_Nonlinearities_for_Virtual_Analog_Applications.pdf#page=7) uses two AC128 PNP germanium transistors. The [Mullard AC128 sheet](https://www.worldradiohistory.com/Archive-Catalogs/Suppliers/MNO/Mullard-Technical-Handbook-Book1-Part1-1974-695-pages.pdf#page=86) identifies a TO-1 package. In the [illustrated bottom view](https://www.worldradiohistory.com/BOOKSHELF-ARH/Education/Learn-About-Simple-Electronics-Ladybird.pdf#page=11) with the coloured mark at upper right, collector is upper right, base is left and emitter is lower right. This orientation applies to the illustrated device.
- Andaz models asymmetric transfer, input coupling, two inverting stages, feedback, DC removal and four-times internal processing, followed by a variable tone low-pass. It does not solve transistor currents, temperature or pickup loading.

### Single-finger chord contacts

The [historical chord list](https://olps.co.za/kiwix/content/wikipedia_en_all_maxi_2024-01/A/Philicorda) varies by model. White and black keys in ascending chromatic order from MIDI 36 play C, A7, Dm, Eb, Em, F, D, G, E7, Am, Bb, G7, Cm, B9, Gm, F7 and C7. This uses the German B/H interpretation for Bb and B9. The close inversions are an approximation. The original contact wiring for a specific 1962 instrument remains unverified.

### Pedal mapping

The [Cathedral operating manual, pp. 6–9](https://www.zikinf.com/manuels/electro-harmonix-cathedral-manuel-utilisateur-en-44281.pdf#page=6) and [contemporary review](https://www.ehx.com/wp-content/uploads/2020/12/vintage-guitar-cath-rev.pdf) guide the controls. Vitalis uses original algorithms. Two spring responses use dispersive networks. Hall, room and plate change path length and diffusion. Reverse uses two overlapping backwards read heads. Flerb adds opposing modulated delay taps. Echo recirculates the pre-delay and Time mixes in diffusion. The left switch engages Infinite while held. Clicking Beat latches it. The 14 full presets include both pedals together with the organ settings.

## Calibration still needed

Compare level-matched recordings of a known unit with the dry output. Start with one Vox switch and one octave at a time at C2, C3, C4, C5 and C6. Record isolated attacks, ten-second sustained tones and release tails. Fit the fixed filter responses, oscillator deviations, contact envelope, vibrato depth and spring impulse response before claiming a hardware match. No original-unit measurements or proprietary pedal firmware were used.
