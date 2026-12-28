# Solder

A guitar amp simulator that simulates the actual circuit. Every resistor, capacitor, tube, transformer and the power supply is a component you can see, edit and replace. AU and VST3 plugins, plus a standalone app, for macOS.

![The amp page with panel controls, live tube readings and the input/output scope](docs/amp.png)

- **Seven amps, drawn part by part** from factory schematics, and an editor for changing them or drawing your own.
- **Real circuit simulation in real time.** The whole amp, power supply included, is solved as one system with the methods SPICE uses, and matches ngspice closely (figures below).
- **Live measurements.** Click any wire for its voltage and waveform, watch tube currents and dissipation, and compare input and output on a two-channel scope.
- **Cabinet impulse responses**, with three built-in cabs to start from.
- **Standalone app** with three sources: your audio interface, an audio file, or a signal generator.

![The circuit page showing the Marshall 1959 S.I.R. schematic with live voltages](docs/circuit.png)

## Amps

| Preset | Component values from |
|---|---|
| Fender Princeton AA964, Princeton Reverb AA1164 | Fender schematics |
| Fender Champ 5F1 | Fender schematic |
| Marshall JCM800 2203 | Marshall preamp and output stage drawings, 1988 |
| Vox AC30 Top Boost | Vox Sound circuit diagram, February 1971 |
| Fender Twin 5F8-A | Fender schematic |
| Marshall 1959 Slash S.I.R. #34/#36 | Marshall 1959 drawing (July 1970), published #34 mod instructions, and builders' accounts of #36, which has no verified schematic |

Each amp's notes list what isn't on the drawings and had to be estimated.

## Install on a Mac

Double-click `Build and Run Solder.command`, or use Terminal as below. You need Apple's developer tools (Xcode, or the smaller Command Line Tools; the script offers to install them) and an internet connection for the first build.

    cd path/to/Solder
    bash build_mac.sh

This builds everything and installs it for your user:

- `~/Applications/Solder.app`
- `~/Library/Audio/Plug-Ins/Components/Solder.component` (AU)
- `~/Library/Audio/Plug-Ins/VST3/Solder.vst3`

It finishes by running the solver tests and Apple's `auval` on the Audio Unit. Add `--universal` to build for Intel and Apple silicon.

On Linux or Windows: `cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build` (VST3 and app). Windows is untested.

## Using it

**Amp** has the panel controls of the loaded circuit and live tube readings. **Circuit** is the schematic. **Cabinet** loads impulse responses (WAV, AIFF, FLAC; drag and drop works).

Editing a circuit:

- Click a part to change its value, tube type or model parameters. The Parts list tab shows everything as an editable table.
- Click a wire to see its voltage and waveform.
- Pick a part on the left and click the board to place it. `W` draws wires, `R` rotates, `F` flips, `Backspace` deletes, `Cmd-Z` undoes, `0` fits the view.
- Give a pot or switch a panel name and it becomes a knob, and a host-automatable parameter (up to 16). Controls of the same kind with the same name are ganged and share one knob.
- If an edit doesn't work electrically, the problem is listed and the last working version keeps playing.
- New amps: amp name menu > New empty amp, or start from "Starter: one gain stage". A circuit needs one Guitar input and one Output probe. Amps save as readable text files in `Documents/Solder Amps`.
- Export SPICE netlist (same menu) writes a deck for ngspice with the same device equations.

**Scope** shows the input and output waves on one time base, on any page. Output can be the amp's speaker terminals in volts or the sound after the cabinet.

The standalone adds, along the top: Guitar in, Audio file or Generator as the source, input channel, Audio settings (interface, sample rate, buffer size) and Render to WAV. If the input looks like a built-in microphone it starts switched off, so it can't howl. The generator makes sine, triangle, square, saw, pulse, sigmoid and noise signals, 20 Hz to 20 kHz, 1 mV to 2 V peak at the amp's input.

Input level: at 0 dB trim, a signal peaking at 0 dBFS reaches the amp as 2 V. If the amp breaks up too early or late compared with the real thing, adjust Input.

Command line: `Solder --render in.wav out.wav "AA964" Volume=7 ir=cab.wav`

## How it works

The whole amp is one system of equations, solved with the methods SPICE uses: modified nodal analysis, trapezoidal-family integration, Newton-Raphson at every sample (about 96 kHz by default). To make that real time, the linear part of the circuit is reduced in advance to a small matrix seen from the nonlinear devices, and only the devices that are conducting take part in each solve. Turning a knob is a low-rank update of that matrix. Because nothing is split into blocks, effects such as supply sag, grid blocking, feedback, speaker loading and bias-shift tremolo come out of the circuit itself.

- Tubes: Koren-type equations fitted to datasheet operating points, with grid current, screen current and interelectrode capacitance.
- Transformers: turns ratio, magnetising and leakage inductance, winding resistance and capacitance, core saturation.
- Power supply: mains sine, winding resistance, vacuum rectifier, filter capacitors, ripple.
- Speaker: impedance from Thiele-Small data. Spring reverb: transducer coils in the circuit, springs as a dispersive delay model.

## Accuracy

`tests/compare_spice.py` compares the engine with ngspice; `tests/unit_tests.cpp` checks operating points against Fender's published voltages. Results from the build this was shipped with:

- Against ngspice at 96 kHz: 0.004 to 0.02 % RMS error for 110 to 440 Hz tones, clean to fully driven; 0.85 % for a 3 kHz tone in heavy overdrive (0.19 % at 192 kHz).
- JCM800, AC30, 5F8-A and S.I.R. amps against ngspice at 96 kHz: 0.001 to 0.07 % RMS error (220 or 330 Hz tones).
- Twin 5F8-A: supplies, bias and stage voltages within 5 % of the figures on Fender's schematic.
- Princeton AA964: all 15 factory test voltages within 7 % (Fender specifies +/-20 %).

That shows the equations are solved correctly and the DC conditions are right. It has not been compared with recordings of a real amp.

Known limits:

- The factory drawings don't give transformer internals. Those values are estimates (usually parts T1, T2, T3), and so are the reverb tank and the Champ's HT voltage and speaker.
- The built-in cabinets are synthesised curves, not measurements. Load a real IR for the best result.
- Not modelled: heater warm-up, component tolerance and ageing, transformer hysteresis, tube noise, speaker breakup.

## Files

`core/` simulation engine (no dependencies) | `plugin/` plugin and UI | `app/` standalone and signal generator | `presets/` amps | `tools/` scripts that made the presets, tube fits and demo riff | `tests/`

## Licences

This project's own code has no licence yet, so all rights are reserved until one is added.

Built on [JUCE](https://juce.com) 9, which is dual-licensed: AGPLv3 or a commercial licence. Personal use is fine; if you distribute builds, one of those applies. Fonts: Barlow and IBM Plex Mono (SIL Open Font License, texts in `assets/`). Fender, Princeton, Champ, Twin, Marshall, JCM800, Vox and AC30 are trademarks of their owners, and Slash is the guitarist's name; all are used only to identify the circuits being modelled. This project isn't affiliated with or endorsed by any of them.
