# Solder marketing kit

| What | Where |
|---|---|
| Website | `site/index.html` (static, no build step) |
| Film, 51 s, 1920 x 1080 | `site/video/solder-promo.mp4` |
| Vertical film, 26 s, 1080 x 1920 | `site/video/solder-vertical.mp4` |
| Short clips: capacitor swap, moving mic, growing room | `site/video/edit.mp4`, `cab.mp4`, `room.mp4` |
| Posts, 1080 x 1350, and a 1500 x 500 banner | `marketing/pictures/` |
| Link preview, 1200 x 630 | `site/img/social-card.png` |

All footage and sound were made by Solder 1.4.0. The guitar is the built-in demo riff.

## Name and lines

**Solder**

- Main line: The schematic is the sound.
- One sentence: Guitar amps and pedals simulated part by part, in real time, from their schematics.
- For guitarists: Change a part on the drawing and hear the change.
- For builders and engineers: Click any wire of a playing amp and see its voltage and waveform.
- For NAM users: Set the knobs, press Train NAM, get an A2 file.
- For recording: Drag the mic, resize the room, and the impulse response is recalculated.

## Descriptions

**50 words.** Solder is a guitar amp and pedal simulator for Mac that solves the whole circuit while you play. Its 21 amps and 8 pedals are drawn part by part, and every part can be changed. Cabinets, mics and rooms are calculated from acoustics, and any rig can be trained into a NAM model.

**Longer.** Open an amp in Solder and you can open its schematic too. Every resistor, capacitor, tube and transformer on it is a part you can click, measure and replace, and the amp keeps playing while you do. The preamp, tone controls, output transformer, speaker load and power supply are solved together as one circuit, about 96,000 times a second, with the methods SPICE uses. Supply sag, blocking distortion and the way tone knobs interact come out of the circuit itself.

There are 21 amps, from the Champ to the Dual Rectifier, and 8 pedals. The cabinet, two close mics and a room mic are calculated from the size of the box, the speakers, where the mics stand and what the room is made of. You can export the result as an impulse response, or train the amp, the pedals or the whole chain into a Neural Amp Modeler A2 file without leaving the app.

Solder runs as an AU, a VST3 and a standalone app on macOS 11 or later, on Apple silicon and Intel.

## Posts

**1. The schematic** (post-1-schematic.png or the vertical film)
This drawing is a playing guitar amp. Solder solves the whole circuit while you play: tubes, transformers, power supply and all. Click a wire to see its voltage. Change a capacitor and hear what it did.
https://github.com/guidefreitas/Solder

**2. The amps** (post-2-amps.png)
21 amps, from a one-knob Champ to a Dual Rectifier, each drawn part by part from a factory, traced or redrawn schematic. Every value is yours to change.

**3. The acoustics** (post-3-acoustics.png or cab.mp4)
Slide the mic from the middle of the cone to its edge. Pull it back 25 cm. Turn a small stone room into a hall. Solder calculates a new impulse response each time, and you can export it for any IR loader.

**4. NAM** (post-4-nam.png)
Build a rig, press Train NAM, and get an A2 file with the full and lite networks. Then flip between the model and the live circuit, or listen to only the difference.

**5. For builders** (edit.mp4)
What does a 470 pF coupling cap do to a JCM800? Swap it and listen. The amp doesn't stop playing.

**Forum or Reddit**
Title: I made an amp simulator that solves the actual schematic in real time

> Solder is a Mac app and AU/VST3 plugin that simulates guitar amps as circuits, with the same methods SPICE uses. You can open the schematic of any of its 21 amps, change parts while it plays, and probe any wire.
>
> It's checked against ngspice (0.001 to 0.07 % RMS error on the JCM800, AC30, Twin 5F8-A and S.I.R. Marshall at 96 kHz; the README has the rest) and against the voltages printed on the drawings where there are any. It hasn't been compared with recordings of real amps, and transformer and speaker values that the drawings don't give are estimates.
>
> It also calculates cabinet, mic and room acoustics, exports impulse responses, and trains NAM A2 models. The big amps need a fast Mac. I'd like to hear what sounds right and what doesn't.

**Film description**
Solder simulates guitar amps from their schematics, part by part, while you play. 0:00 The circuit, 0:03 Probe a wire, 0:08 Turn a knob, 0:13 Swap a capacitor, 0:19 21 amps, 0:26 8 pedals, 0:31 Move the mic, 0:36 Build a room, 0:41 NAM. Demo guitar from DryGuitarSamples by Mike Oliphant (CC BY 4.0), edited.

## Keep it true

- **Accuracy** means agreement with ngspice and with printed voltages. Don't say that Solder matches a real amp: nobody has compared them.
- **Acoustics** are physical models with typical speaker and microphone curves. "Calculated" is right. "Measured" and "captured" are not.
- **Slash S.I.R. #36, ODR-Mini 2 and Schaffer** are partly reconstructions. The README says how.
- **Names** of amps, pedals, mics and people identify what is modelled. Don't use makers' logos or suggest that they endorse Solder.
- **Licence:** Solder's own source code is Apache 2.0. The finished app and plugins also contain JUCE, so don't call the downloads Apache licensed.
- **Credit** Mike Oliphant (CC BY 4.0, edited) wherever the demo riff is heard.
- **Not notarized:** say so near a download link, with the Open Anyway steps.
