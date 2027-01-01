# Solder marketing kit

| What | Where |
|---|---|
| Website | `site/index.html` (static, no build step) |
| Film, 83 s, 1920 x 1080 | `site/video/solder-promo.mp4` |
| Vertical film, 26 s, 1080 x 1920 | `site/video/solder-vertical.mp4` |
| Short clips: capacitor swap, mods, moving mic, growing room, walking around the amp, guitar volume, Variac, rigs, studio rack, EQ | `site/video/edit.mp4`, `mods.mp4`, `cab.mp4`, `room.mp4`, `walk.mp4`, `guitar.mp4`, `variac.mp4`, `rigs.mp4`, `rack.mp4`, `eq.mp4` |
| Posts, 1080 x 1350, and a 1500 x 500 banner | `marketing/pictures/` |
| Link preview, 1200 x 630 | `site/img/social-card.png` |

All footage and sound were made from the code of Solder 1.12.0, except the NAM pictures, which are from earlier versions. The guitar is the built-in demo riff.

## Name and lines

**Solder**

- Main line: The schematic is the sound.
- One sentence: Guitar amps and pedals simulated part by part, in real time, from their schematics.
- For guitarists: Change a part on the drawing and hear the change.
- For builders and engineers: Click any wire of a playing amp and see its voltage and waveform.
- For NAM users: Set the knobs, press Train NAM, get an A2 file.
- For tinkerers: One click puts a well-known mod in the amp, and one click takes it out.
- For recording: Drag the mic, resize the room, and the impulse response is recalculated.

## Descriptions

**50 words.** Solder is a guitar amp and pedal simulator for Mac and Windows that solves the whole circuit while you play. Its 39 amps, 9 pedals and seven studio units are drawn part by part, and every part can be changed. Cabinets, mics and rooms are calculated from acoustics, and your sound can be trained into a NAM model.

**Longer.** Open an amp in Solder and you can open its schematic too. Every resistor, capacitor, tube and transformer on it is a part you can click, measure and replace, and the amp keeps playing while you do. The preamp, tone controls, output transformer, speaker load and power supply are solved together as one circuit, about 96,000 times a second, with the methods SPICE uses. Supply sag, blocking distortion and the way tone knobs interact come out of the circuit itself.

There are 39 amps, from the Champ to the Diezel VH4, 9 pedals, and 17 ready-made rigs that follow published gear lists. 77 well-known mods go into the circuits with one click. The amp reacts to the guitar and cable in front of it, to the speaker you choose and to a Variac on the mains. A studio rack comes last, with a 1176, an LA-2A, a Fairchild 670, a Pultec EQP-1A and three tape echoes simulated from their schematics, next to a delay, a reverb and up to four of your own VST3 effects. The cabinet, two close mics and a room mic are calculated from the size of the box, the speakers, where the mics stand and what the room is made of. On headphones you can stand in the room yourself instead. You can export the result as an impulse response, or train the amp, the pedals or the whole chain into a Neural Amp Modeler A2 file without leaving the app.

You can also describe a circuit to a language model, with your own API key or a model on your computer. It picks the parts, Solder draws, simulates and measures the circuit, and you play the result.

Solder runs as an app, AU and VST3 on macOS 11 or later (Apple silicon and Intel), and as an app and VST3 on 64-bit Windows 10 and 11. Training NAM models needs the Mac app.

## Posts

**1. The schematic** (post-1-schematic.png or the vertical film)
This drawing is a playing guitar amp. Solder solves the whole circuit while you play: tubes, transformers, power supply and all. Click a wire to see its voltage. Change a capacitor and hear what it did.
https://github.com/guidefreitas/Solder

**2. The amps** (post-2-amps.png)
39 amps, from a one-knob Champ to a four-channel Diezel, each drawn part by part from a factory, traced or redrawn schematic. Every value is yours to change.

**3. The acoustics** (post-3-acoustics.png or cab.mp4)
Slide the mic from the middle of the cone to its edge. Pull it back 25 cm. Turn a small stone room into a hall. Solder calculates a new impulse response each time, and you can export it for any IR loader.

**4. NAM** (post-4-nam.png)
On a Mac, set up your sound, press Train NAM, and get an A2 file with the full and lite networks. Then flip between the model and the live circuit, or listen to only the difference.

**5. For builders** (edit.mp4)
What does a 470 pF coupling cap do to a JCM800? Swap it and listen. The amp doesn't stop playing.

**6. The rigs** (post-5-rigs.png or rigs.mp4)
Seventeen complete rigs, from published gear lists and settings. Each one tells you where it differs from the real thing, and every part of it can be changed.

**7. The Variac** (variac.mp4)
Turn the wall voltage from 120 down to 70 while you play. The supplies, the bias and the tube heaters all follow.

**8. The mods** (mods.mp4)
One wire turns a Bassman's two channels into one with more gain. Solder has 77 mods like that for 35 amps: one click in, one click out, and the schematic shows what changed.

**9. The rack** (post-6-rack.png or rack.mp4)
A 1176, an LA-2A, a Fairchild 670, a Pultec and three tape echoes, simulated from their schematics like the amps. Put them in any order, with your own VST3 effects in between.

**10. The AI page** (site/img/ai-fuzz.webp)
"A two-transistor silicon fuzz that gets thick but cleans up when I play softly." Claude picked the parts, Solder drew the schematic, simulated it and measured it. Then you plug in.

**Forum or Reddit**
Title: I made an amp simulator that solves the actual schematic in real time

> Solder is an app and plugin for Mac and Windows that simulates guitar amps as circuits, with the same methods SPICE uses. You can open the schematic of any of its 39 amps, change parts while it plays, and probe any wire.
>
> It's checked against ngspice (0.001 to 0.07 % RMS error on the JCM800, AC30, Twin 5F8-A and S.I.R. Marshall at 96 kHz; the README has the rest) and against the voltages printed on the drawings where there are any. It hasn't been compared with recordings of real amps, and transformer and speaker values that the drawings don't give are estimates.
>
> It also calculates cabinet, mic and room acoustics, exports impulse responses, and trains NAM A2 models. The biggest amps need a fast computer, and I haven't heard from anyone who has tried the Windows version with a real audio interface yet. I'd like to hear what sounds right and what doesn't.

**Film description**
Solder simulates guitar amps from their schematics, part by part, while you play. 0:00 The circuit, 0:03 Probe a wire, 0:08 Turn a knob, 0:13 Swap a capacitor, 0:19 Try a mod, 0:25 39 amps, 0:33 9 pedals, 0:37 Variac, 0:43 Rigs, 0:50 Move the mic, 0:55 Build a room, 1:01 Studio rack, 1:09 A circuit designed by AI, 1:13 NAM. Demo guitar from DryGuitarSamples by Mike Oliphant (CC BY 4.0), edited.

## Keep it true

- **Accuracy** means agreement with ngspice and with printed voltages. Don't say that Solder matches a real amp: nobody has compared them.
- **Acoustics** are physical models with typical speaker and microphone curves. "Calculated" is right. "Measured" and "captured" are not.
- **Slash S.I.R. #36, ODR-Mini 2 and Schaffer** are partly reconstructions. The README says how.
- **Names** of amps, pedals, mics and people identify what is modelled. Don't use makers' logos or suggest that they endorse Solder.
- **Licence:** Solder's own source code is Apache 2.0. The finished app and plugins also contain JUCE, so don't call the downloads Apache licensed.
- **Rigs** follow published gear and settings. Don't say that they sound like a record, or that a guitarist uses or approves of Solder. Put a guitarist's name in an advert only if you're sure you may.
- **Windows:** passes the automatic tests. Nobody has reported playing it through a real interface.
- **Mods, pickups, studio units** are calculated. None has been compared with the real thing. Amp feedback was tested with synthetic strings.
- **AI:** people need their own API key, which costs money, or a model on their own computer. Don't say the designs sound good or are safe to build. The three examples are by Claude Opus 5.6.
- **Credit** Mike Oliphant (CC BY 4.0, edited) wherever the demo riff is heard.
- **Not notarized or signed:** say so near a download link, with the Open Anyway steps for Mac and Run anyway for Windows.
