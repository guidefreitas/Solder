# Solder

A guitar amp and pedal simulator that simulates the actual circuits. Every resistor, capacitor, tube, transformer and the power supply is a component you can see, edit and replace. AU and VST3 plugins, plus a standalone app, for macOS. On Windows, the VST3 and the app.

![The amp page with panel controls, live tube readings and the input/output scope](docs/amp.png)

- **Thirty-nine amps, drawn part by part** from factory schematics, or owners' and builders' drawings where there is none, and an editor for changing them or drawing your own.
- **Well-known mods, one click each**, such as the one-wire cascade on a Bassman or R9 in a 5150. Hear before and after, and see on the schematic what changed.
- **Nine pedals, simulated the same way**: Tube Screamer, SD-1, RAT, Fuzz Face, Klon Centaur, Nobels ODR-Mini 2, Rangemaster, Schaffer Replica and the Boss NS-2 noise gate, plus a starter circuit for building your own.
- **Guitar and cable.** Pickup, volume, tone and cable are simulated together with the first pedal or amp they're plugged into, so a Fuzz Face cleans up when you turn the guitar down.
- **Rigs.** Seventeen ready-made ones after famous guitarists, among them Slash, Zakk Wylde and David Gilmour, and your own: amp, pedals, cabinet, mics, room, EQ, delay and reverb under one name, back with a click.
- **Real circuit simulation in real time.** The whole amp, power supply included, is solved as one system with the methods SPICE uses, and matches ngspice closely (figures below).
- **Variac and power line.** Dial the mains voltage from 60 to 140 V while you play, or from 120 to 280 V on a 240 V line. Supplies, bias and tube heaters follow, as in the amp. Switch the line between 50 and 60 Hz.
- **Amp feedback.** Hold a note and it grows into singing feedback, as near a loud amp, even on headphones.
- **Live measurements.** Click any wire for its voltage and waveform, watch tube currents and dissipation, and compare input and output on a two-channel scope.
- **Cabinet, microphones and room, calculated from acoustics.** Choose the box size, open or closed back and one to four speakers, drag two mics around in front of it, add a room mic in a room you describe, and mix them. Your own impulse responses still work, alone or in the mix.
- **In the room, for headphones.** Instead of listening through microphones, stand in the room with the amp: each ear hears the cabinet and every reflection from its own direction. Walk around on the floor plan and turn your head.
- **Parametric equalizer** after the cabinet: up to ten points, drawn over live spectra of the sound before and after it.
- **Effects rack** after the cabinet, in any order: studio classics simulated from their schematics like the amps (UREI 1176LN, Teletronix LA-2A, Fairchild 670, Pultec EQP-1A, Echoplex EP-3, Binson Echorec and Roland Space Echo), digital or tape echoes that follow the DAW's tempo, a plate, a hall, or a reverb impulse response of your own. Your own VST3 effects fit in it too.
- **Tuner** that mutes the sound while you tune.
- **Standalone app** with three sources: your audio interface, an audio file (a real guitar DI is built in), or a signal generator.
- **Tolerance and wear.** Real amps of the same model differ. Give every part a value within its tolerance, age it, and see which parts matter.
- **NAM training.** Make a Neural Amp Modeler A2 file of any amp, pedal or both, at any knob settings, from inside the app, with a report of how far it is from the circuit.
- **NAM playback.** Load a `.nam` file, flip between it and the live circuit at matched volume, or listen to only the difference.

![The circuit page showing the Marshall 1959 S.I.R. schematic with live voltages](docs/circuit.png)

## Amps

| Preset | Component values from |
|---|---|
| Fender Princeton AA964, Princeton Reverb AA1164 | Fender schematics |
| Fender '65 Deluxe Reverb AB763 | Fender schematic |
| Fender Champ 5F1 | Fender schematic |
| Marshall JCM800 2203 | Marshall preamp and output stage drawings, 1988 |
| Marshall JCM800 2203 Zakk Wylde (2203ZW) | The 2203 drawings above, with 6550s and the bias parts technicians report for Marshall's 6550 amps; no drawing of the 2203ZW was found |
| Vox AC30 Top Boost | Vox Sound circuit diagram, February 1971 |
| Vox AC4 (single-ended Class A) | Vox drawing V-1-1, US version |
| Fender Twin 5F8-A | Fender schematic |
| Marshall 1959 Slash S.I.R. #34/#36 | Marshall 1959 drawing (July 1970), published #34 mod instructions, and builders' accounts of #36, which has no verified schematic |
| Mesa/Boogie Mark IIC+ (100 W, graphic EQ, no reverb) | Owners' schematic traced from real amps, posted on the Boogie forum; Mesa's own drawing is reported to have errors |
| Soldano SLO-100 | [Rob Robinette's schematic](https://robrobinette.com/How_the_Saldano_SLO-100_Works.htm), a builder's redrawing with voltages; no factory drawing was found |
| Peavey 5150 (original 120 W head) | Peavey drawing 81501510, February 1992 |
| Fender Twin Reverb AB763 | Fender schematic |
| Matchless DC-30 | Owner's hand-drawn schematic of an early amp, with voltages |
| Mesa/Boogie Dual Rectifier (four 6L6s) | Owner's schematic traced from an RF-1F board, June 1993, with voltages |
| Fender Bassman 5F6-A | Fender schematic |
| Fender Tweed Deluxe 5E3 | Fender schematic, with the voltages Rob Robinette publishes as typical |
| Fender Blues Junior | Fender schematic 049301 revision D, 1998, with voltages |
| Marshall JTM45 | Marshall "JTM 45 basic schematic for trem amps", without the tremolo |
| Marshall 1987 50 W Plexi | Unicord/Marshall drawing 70-19-11, July 1970 |
| Hiwatt DR103 | Drawing in the Hiwatt owner's manual |
| Orange OR120 (Graphic, MkII) | 1972 circuit as redrawn by B. Hickmott, 2004 |
| Ampeg SVT (Channel One, six 6550s), a bass amp | Joe Piazza's redrawings of the 1972 preamp and the 6550 power amp on drtube.com; no voltages, so the supplies follow what technicians report |
| Marshall Silver Jubilee 2555 (100 W) | Marshall drawings 2555 STD, amp issue 3 and power supply issue 2, June 1988 |
| Laney Supergroup LA100BL (Mk1, 1969) | Owner's schematic of a 1969 amp, published at [drtube.com](https://www.drtube.com/laney); no Laney drawing was found |
| Sunn Model T (first version, 150 W) | Sunn drawing D-1029, September 1973, with voltages |
| Roland JC-120 Jazz Chorus (channel 2, stereo) | S. Nagata's traced schematic of a JC-120U, revision b, at juggbox.blog.jp |
| Dumble Overdrive Special (one 100 W amp, late 1997) | An owner's drawing with measured values and voltages, ["1997 Humble Overdraft Specimen"](https://www.schematicheaven.net/dumbleamps/97fullschem.pdf), and that person's notes |
| Trainwreck Express (EL34s) | [Version A1a](https://www.schematicheaven.net/newamps/trainwreck_express.pdf) of the circuits collected in the 1990s, from someone who had been inside a real one; not a measured drawing |
| Bogner Ecstasy (101B type, EL34s) | An owner's traced drawing of the overdrive channels at el34world.com, and MarkTheRence's redraw of a modified Ecstasy for the clean channel and power amp; no factory drawing was found |
| Diezel VH4 | Drawings of the recent version made in December 2012 by a member of the guitar-gear.ru forum, with supply voltages |
| Fender Super Reverb AB763 | Fender schematic |
| Vox AC15 (EF86 Normal channel and Vib/Trem channel) | JMI drawing OA/031, April 1960, as modified in February 1961 |
| Friedman BE-100 | An amp builders' drawing of the "BE-100 v2" (Equinox and Patrice Frey, revision 1.5, 2014). Friedman publishes no schematic |
| Supro Thunderbolt S6420 (1966) | C. J. Poulos's tracing of a real amp, 2004, with voltages, checked against two later redrawings |
| Two-Rock Signature '83 (John Mayer's 50 W Custom Reverb) | [The Tone Geek's](https://www.thetonegeek.com/single-post/inside-john-mayer-s-two-rock-signature-83-decrypting-the-censored-2004-gut-shots-with-physics-for) netlist, revision 3.1: owners' tracings of sister amps plus values deduced from photos and a commercial plugin |
| Marshall JMP-1 (the preamp on its own, no power amp) | [Marshall JMP1-61-04, issue 10](https://www.drtube.com/schematics/marshall/jmp1-61-04.pdf) (2001) |
| Tone King Imperial MK II | Tone King's drawing of the amp before it, the 20th Anniversary Imperial (models 200 and 202, rev B). No schematic of the MK II was found |

Each amp's notes list what isn't on the drawings and had to be estimated.

## Circuit mods

**Mods** on the Amp page lists the changes players and technicians are known for making to that amp, each with what it does, the parts it changes and a link to where it was described. Switch one on and it is made in the circuit itself: the schematic moves there, and marks what is new, what a part's value was and which parts or wires are gone. Several can be in at once, and one that changes the same part as another takes its place. **Before** and **After** compare the sound with and without all of them, with the knobs and your own changes left alone. Undo works as for any other edit, and saved amps, rigs and projects keep the mods.

There are mods for all the amps except the starter amp, the Ampeg SVT, the Roland JC-120, the Marshall JMP-1 and the Tone King Imperial MK II. Not every source is about exactly that amp: where a mod was described for a relative with the same stage, its source line says so. None has been compared with a modded amp. The Marshalls can also have Drake transformers, output and mains. Their impedance, voltages and sag are published; their inductance and leakage are not, so those are scaled from the core size and impedance. They are in [`mods/mods.txt`](mods/mods.txt), a text file; [`core/Mods.h`](core/Mods.h) explains the format. `solder_mod_tests` puts every mod in its amp and checks that it can be heard (the slower tremolos and the Blues Junior's cooler bias aside), that no tube is overloaded by it, and that taking it out gives the amp back. `solder_mod_tests tell` prints what each one does to the wiring and the level.

## Pedals

![The Pedals page with a Tube Screamer and a RAT in front of the amp](docs/pedals.png)

| Pedal | Component values from |
|---|---|
| Tube Screamer TS-808 | Original drawing MP-D01201A |
| Boss SD-1 Super Overdrive | Boss schematic |
| ProCo RAT (LM308) | Parts lists published by [ElectroSmash](https://electrosmash.com/proco-rat) and Tonepad |
| Fuzz Face (AC128 germanium) | Parts list published by [ElectroSmash](https://electrosmash.com/fuzz-face) |
| Klon Centaur | Traced schematic and matching board netlist in [grant-cox/KLON](https://github.com/grant-cox/KLON) |
| Nobels ODR-Mini 2 | No schematic of the Mini 2 is published. This is the ODR-1 from [Aion FX's Andromeda](https://aionfx.com/app/files/docs/andromeda_documentation.pdf) with the low cut from their [Nordland ODR-C tracing](https://aionfx.com/news/tracing-journal-nordland-odr-c-custom-overdrive/) |
| Dallas Rangemaster (OC44) | Parts list published by ElectroSmash |
| SoloDallas Schaffer Replica | The Storm version, from [Aion FX's tracing](https://aionfx.com/news/tracing-journal-solodallas-storm/) |
| Boss NS-2 Noise Suppressor | Boss drawing (ET board 7510452000), and Mitsubishi's M5207L01 data sheet for its volume chip |
| Starter pedal | A small op-amp distortion to build on |

The Pedals page holds up to three, played left to right into the amp. Click a pedal's name to change it, the footswitch to turn it on or off, and **Circuit** to open its schematic.

The pedals start at about the same loudness as with them switched off, except the Rangemaster, which is a booster and starts about 6 dB louder. If they distort more than you expect, look at the guitar level at the bottom of the page: an interface set too hot makes every pedal and amp clip early. Turn Input down until it reads what a guitar gives, roughly 0.1 to 1 V peak.

**Auto level to 0.5 V**, at the bottom left of the page, does that for you. It learns how loud you play and sets one gain so that your loudest peaks reach 0.5 V and never pass it, with passive or active pickups. Soft notes stay soft, and silence and hum aren't raised. It adds no delay, so the first note louder than any before it is flattened for a moment while the gain comes down. When you change to a quieter guitar it comes up again after about ten seconds of playing. It replaces the Input knob while it's on, and it can't repair clipping inside the audio interface, so the page tells you when the signal arrives at full scale. NAM training always uses the Input knob instead.

**Making your own:** click a pedal's name (or Add a pedal) and choose *New pedal from the starter circuit*. It opens on the Circuit page as a complete working pedal: input, op-amp gain stage with a Drive knob, clipping diodes, Level, output, and a 9 V supply with its 4.5 V midpoint. Its notes suggest first changes. Give a pot or switch a name and it becomes a knob on the pedal, up to eight, and a host-automatable parameter. Pedals save as text files in `Documents/Solder Pedals`.

**The noise gate** goes first, before any distortion. Turn Threshold up until the noise between notes just disappears; further up it cuts off the ends of notes. Decay is how slowly it closes. At full Threshold it opens for about 50 mV, and at 8, where it starts, for about 2 mV. It takes about half as much processor time as the Mark IIC+, more than any other pedal.

The electronic bypass switches of the TS-808, SD-1 and NS-2 aren't drawn; the footswitch switches the whole pedal out, like true bypass. The Fuzz Face and Rangemaster drawings include a pickup and the guitar's volume knob, because the way they load the guitar is part of their sound. With **Guitar and cable** on (see below), that guitar takes the drawn one's place and the pedal's own Guitar knob is out of use.

## Designing circuits with AI

The **AI** page asks a language model for a new amp, pedal or piece of studio gear. The same is in the amp and pedal menus as *Design a new ... with AI*. Describe the sound, a circuit you know, or both, and press Ask.

The model writes a parts list. Solder draws the schematic from it, simulates it and measures voltages, heat, gain, distortion, hum, frequency response, howling, processor load and what each knob does. Mistakes and measurements go back to the model, up to seven rounds in all, and the best working version is kept. That takes a few minutes, and it carries on while you play or close the window. **Play it** loads the result, and until then nothing you have loaded changes. Afterwards it's a circuit like any other, with knobs, a schematic, parts to change and a file to save. To change it, say what should be different. To start from the amp or pedal you have loaded, tick *Start from*.

- **Claude Code instead of a key** (only if you build Solder yourself; the ready-made builds don't have it yet): choose *Claude Code* to have [Claude Code](https://code.claude.com/docs/en/setup) on your computer do the asking, with whatever it's signed in with. With a Claude plan the requests count towards the plan's usage limits. Solder starts the program without tools, in an empty folder, and never sees the sign-in. It needs a recent version (`claude update`). If Solder doesn't find it, enter the full path of `claude`. Some DAWs don't let plugins start programs: use the app there. Claude Code keeps the conversations like its own. Everyone uses their own account: you sign in to Claude Code yourself, with your own plan or API key, and Solder can't do it for you. If you build a product on this, read [Anthropic's conditions](https://code.claude.com/docs/en/legal-and-compliance) for running Claude Code in products.
- **Otherwise you need an API key** from Anthropic, OpenAI or Google, and they bill you for what you use. A Claude or ChatGPT subscription is not a key. *Another or local* is for any service with OpenAI's chat format, such as [Ollama](https://ollama.com) on your own computer, which needs no key. Give a local model at least 16,000 tokens of context, or the instructions don't fit.
- **What is sent:** your description, the circuits of that conversation with their measurements, and the loaded circuit if you tick *Start from*. No audio. Nothing is sent before you press Ask, apart from fetching the list of models once there's a key.
- **Where the key is kept:** in the Mac's Keychain, in the Windows Credential Manager, or on Linux in a file that only you can read. It's never in a project, a rig or an amp file. The Mac may ask for permission when another program, such as your DAW, or a new version of Solder reads it. If no key is saved, `ANTHROPIC_API_KEY`, `OPENAI_API_KEY` and `GEMINI_API_KEY` are used.
- **What the check can't tell you:** whether it sounds good, or whether a circuit named after a real one matches it. The values are the model's. Don't build an amp from it without someone who knows high voltage going through it.

The parts list format and the rules given to the model are in `ai/guide.txt`.

## Install on a Mac

Ready-made builds are on the [Releases page](https://github.com/guidefreitas/Solder/releases), with instructions in the zip.

To build it yourself, double-click `Build and Run Solder.command`, or use Terminal as below. You need Apple's developer tools (Xcode, or the smaller Command Line Tools; the script offers to install them) and an internet connection for the first build.

    cd path/to/Solder
    bash build_mac.sh

This builds everything and installs it for your user:

- `~/Applications/Solder.app`
- `~/Library/Audio/Plug-Ins/Components/Solder.component` (AU)
- `~/Library/Audio/Plug-Ins/VST3/Solder.vst3`
- and a zip of all three in `build-mac/`

It finishes by running the solver tests and Apple's `auval` on the Audio Unit. Add `--universal` to build for Intel and Apple silicon.

On Linux: `cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build` (VST3 and app). The AI page needs libcurl's headers there for `https` (`libcurl4-openssl-dev` on Debian and Ubuntu).

## Install on Windows

Every push to `main` builds a zip for 64-bit Windows 10 and 11 with `Solder.exe`, `Solder.vst3` and instructions. It is on the run's page under [Actions](https://github.com/guidefreitas/Solder/actions/workflows/build.yml), and releases from 1.5.0 on have it too. It has been through the automatic tests on Windows, but hardly been played there yet.

To build it yourself, install [Visual Studio](https://visualstudio.microsoft.com/downloads/) (Community or the Build Tools) with *Desktop development with C++* and its optional component *C++ Clang tools for Windows*, plus [Git](https://git-scm.com/downloads/win). Then, in PowerShell:

    cd path\to\Solder
    powershell -ExecutionPolicy Bypass -File build_windows.ps1

The zip ends up in `build-windows\`. Clang isn't optional in practice: the solver's fast paths are written for it, and with Microsoft's own compiler many amps are too slow to play.

What's different on Windows:

- **Audio drivers:** for the shortest delay in the app, set Audio settings to *ASIO* and pick your interface's driver. Without one, try *Windows Audio (Exclusive Mode)*. In a DAW, the DAW's driver counts. ASIO puts the Windows app under the GPLv3, unless you have Steinberg's own licence; `build_windows.ps1 -NoAsio` leaves it out.
- **NAM training** from the app needs a Mac or Linux. Playing `.nam` files works.
- **Command line:** PowerShell doesn't wait for a windowed app, so render with `Start-Process -Wait .\Solder.exe -ArgumentList '--render in.wav out.wav "AA964"'`.

## Using it

**Rigs** holds complete sounds. **Guitar** is the pickup, its knobs and the cable. **Pedals** is the pedalboard. **Amp** has the panel controls of the loaded amp and live tube readings. The **Circuit** button on the amp and on each pedal opens its schematic (`Cmd-E` goes there and back). The menu at the schematic's top right switches between the amp and the pedals; the Parts page has the same menu. **Parts** and **NAM** are described below. **Rigs**, **Cabinet** and **EQ** have their own sections.

Editing a circuit:

- Click a part to change its value, tube type or model parameters. The Parts list tab shows everything as an editable table.
- Click a wire to see its voltage and waveform.
- Pick a part on the left and click the board to place it. `W` draws wires, `R` rotates, `F` flips, `Backspace` deletes, `Cmd-Z` undoes, `0` fits the view.
- Give a pot or switch a panel name and it becomes a knob, and a host-automatable parameter (up to 16). Controls of the same kind with the same name are ganged and share one knob.
- A rotary switch that connects one contact at a time is a part of its own: name it and it becomes a stepped knob. The Matchless DC-30's Tone is one.
- A rotary switch whose contacts stay closed as you turn further is several switches with the same panel name. Set `steps` to its number of positions, and `from` on each switch to the first position in which it is closed. The Orange OR120's F.A.C. is one.
- If an edit doesn't work electrically, the problem is listed and the last working version keeps playing.
- New amps: amp name menu > New empty amp, or start from "Starter: one gain stage". A circuit needs one Guitar input and one Output probe. Amps save as readable text files in `Documents/Solder Amps`.
- Export SPICE netlist (same menu) writes a deck for ngspice with the same device equations.

**Scope** shows the input and output waves on one time base, on any page. Output can be the amp's speaker terminals in volts, the sound after the cabinet, or the amp's input after the pedals.

The standalone adds, along the top: Guitar in, Audio file or Generator as the source, input channel, Audio settings (interface, sample rate, buffer size) and Render to WAV. If the input looks like a built-in microphone it starts switched off, so it can't howl. The generator makes sine, triangle, square, saw, pulse, sigmoid and noise signals, 20 Hz to 20 kHz, 1 mV to 2 V peak at the amp's input.

Input level: at 0 dB trim, a signal peaking at 0 dBFS reaches the amp as 2 V. If the amp breaks up too early or late compared with the real thing, adjust Input.

Command line: `Solder --render in.wav out.wav "AA964" Volume=7 pedal="Tube Screamer" Drive=3 ir=cab.wav`, a ready-made mod with `mod="Bright cap off"`, a whole rig with `rig="Zakk Wylde: Ozzy rhythm"` or `rig=file.solderrig`, or cabinet settings such as `micBon=1 roomon=1 roomWalls=2` in place of `ir`. `cabout=`, `roomout=` and `irout=` export the impulse responses at the input file's sample rate. Knobs belong to the amp, or to the last pedal named before them.

## Rigs

![The Rigs page: the list, and what is in the Slash rig](docs/rigs.png)

A rig is everything between the guitar and the output: pedals, amp with its Variac, cabinet, mics, room, EQ, delay and reverb, and a NAM model if one is loaded. Click one and it loads, with a short fade in between. The input and output levels, the oversampling and the quality stay as they are, because they belong to your guitar and your computer. So do the switch on the Guitar page and what it knows about your own guitar.

- Search looks at names, players, amps, pedals and notes. The buttons below it show your favorites, one group (Clean, Crunch, High gain, Lead) or only your own rigs. `<` and `>` at the top step through what the list shows.
- **Save as new rig** keeps the sound you hear. **Save** updates a rig of your own, and **Go back** returns to the sound from before the last rig, unsaved changes included. `Cmd-R` opens the page, and `Cmd-S` saves the rig while you're on it.
- Your rigs are files in `Documents/Solder Rigs`. Each holds everything it needs, impulse responses and edited circuits too, so you can pass it on: drop it on the window to open it.

The ready-made rigs follow published gear lists and settings where there are any. Each one says what it is based on, and **Where this differs from the real rig** lists what Solder replaces, leaves out or guesses. They are all set to the same loudness with the built-in riff. They were not matched to the recordings, and the players and makers named have nothing to do with Solder.

## Guitar and cable

![The Guitar page: a single coil played as a humbucker on a longer cable](docs/guitar.png)

A pickup is a coil that resonates with the cable's capacitance, and the volume and tone knobs, the cable and whatever it's plugged into all change that. The Guitar page puts this in front of the first pedal that's on, or of the amp. It is off until you switch it on, and older projects sound as they did.

- **The guitar in your hands:** choose your pickup, the length of your cable and the interface's input. They have colored the signal once already, and Solder takes that out first. With the same guitar and cable on both sides the signal passes unchanged. **Use this for new projects** remembers it on this computer.
- **The guitar you hear:** pickup (single coil, P-90, vintage or high output humbucker), cable from 0.5 to 20 m, **Volume** and **Tone**. All can be automated, and are saved in projects and rigs.
- Leave your own guitar's knobs all the way up and use the ones here. Solder can't tell where your own volume knob is, and calculates as if it were at 10. Turning it down still works as it always did, but the Fuzz Face, for instance, won't feel it the way it feels the knob on the page.

The guitar and the circuit are solved together at every step. With the same guitar drawn into the Fuzz Face's schematic as ordinary parts, the output differs by about -60 dB. Only the first pedal or amp loads the guitar; the pedals after it still don't load each other. The plot shows the guitar into a 1 megohm input.

Resistance and inductance are typical published values. The pickups' losses and how loud they are next to each other are estimates. It changes the electrical part of the sound only: where a pickup sits under the strings, and how many strings' width it covers, stays that of your guitar. A setup that brings back a lot of treble, such as a line input, also raises the hiss.

NAM training leaves it out. On the command line: `guitar=1 guitarPickup=3 guitarVolume=7 guitarTone=8 guitarCable=6 myPickup=0 myCable=5 myInput=0`. `myPickup` counts from 0: single coil, P-90, vintage humbucker, high output humbucker, active. `guitarPickup` is 0 for the same as yours, then 1 to 4 in that order.

## Processor load and quality

The bottom bar shows **Load**: how much of the time available for each audio buffer the slowest recent one took. Close to 100 % the sound starts to crackle. Next to it is the number of dropouts, and why they probably happened (Low Power Mode, a small buffer, other programs). Click the meter to start the count again.

**Quality** says what Solder may do about it:

- **Auto** (the default) plays at the project's own settings until the slowest buffers pass about 75 %. Then it goes down one step at a time: first Split simulation, where the amp has it, then a lower simulation rate for the amp, then for the pedals. After 30 seconds of playing with enough room it goes back up one step. If that turns out to be too much, it waits longer before the next try.
- **Eco** always uses the lightest version: split, and simulated at 44.1 or 48 kHz.
- **Normal** always uses Split simulation, and at most about 96 kHz.
- **Best** always uses the project's own settings: its oversampling, and its Split switch.

A lower rate halves the work, roughly, and mostly changes the highest overtones of heavy distortion. The new version of the amp carries on from the state of the old one, so a change in the middle of a note doesn't click or restart the tubes. The status text says which version is playing.

Rendering to a file, bouncing in a DAW and NAM training always use the project's own settings. The choice belongs to the computer and applies to every copy of Solder running on it; projects don't store it. At host rates of 88.2 kHz and up, all four add 7 to 20 samples of delay so that a change of quality doesn't shift the sound; Solder reports it to the host.

## Cabinet, microphones and room

![The Cabinet page: a 4x12 with two microphones, their responses and the mixer](docs/cabinet.png)

- **Cabinet:** 22 presets, or set the width, height, depth, open back, speaker type (twenty, among them eleven Celestions, three Jensens and the EVM12L Black Label) and one to eight speakers yourself, in one size and type. The box grows if the speakers don't fit.
- **Mics A and B:** SM57, MD 421, e 906, R-121, U 87 or an omni condenser. Drag them in the front view, and set distance and angle in the view from above. Two mics add and cancel because of the difference in travel time; **Line up in time** removes it.
- **Room:** width, length and height; floor, wall (drywall, brick, concrete, stone, wood) and ceiling materials; absorbing panels, corner bass traps and diffusers. Drag the cabinet and the room mic on the floor plan. The page shows the reverberation time and how the sound dies away.
- **Mixer:** level, pan, solo and polarity for mic A, mic B, the room mic and an impulse response strip. Drop a WAV, AIFF or FLAC on the page to load one; it plays alone until you switch a mic back on.
- **Export IR** saves the cabinet, the room, or cabinet and room as a 24-bit WAV at 44.1 to 96 kHz, for any impulse response loader. Mic levels, pans, polarity, and the low and high cut are included; solo, the impulse response strip and the overall level are not. The room is exported even if its mic is switched off, at that strip's level. Cabinet and room exported separately add up to the combined file, as long as the loader doesn't trim or normalise them.

### In the room, for headphones

![The Room tab with the listener on the floor plan](docs/in-the-room.png)

**In the room**, at the top right of the Cabinet page, replaces the microphones by you. Drag yourself around on the Room tab's floor plan, turn by the nose, and set how high your ears are. It's made for headphones; over speakers it sounds wrong.

- The mixer's strips aren't heard, and neither is a cabinet impulse response of your own, because that already holds a microphone's sound. The low cut, high cut and level still work, and so do the EQ, delay and reverb after it.
- The left and right speakers of a stereo amp, such as the JC-120, each sound from their own place.
- Loudness stays about the same as you walk away, as when you move a microphone, and the time the sound takes to reach you is left out, so playing doesn't feel late.
- The setting is saved in projects and rigs. NAM training and Export IR leave it out, and rendering to WAV includes it. A NAM model with the cabinet inside is played as it is, without the room.

### The calculation

Nothing here is simulated in real time. Each change calculates new impulse responses in the background, and the amp plays through those by convolution. Projects saved before this page existed keep the sound they had.

How it's calculated:

- Speaker and box: Thiele-Small parameters, with the air in the box as a duct closed by the back panel or its opening. A wave travels out along the cone, and the sound at the mic is the sum over small pieces of it (Rayleigh integral), plus waves from the cabinet's edges and, with an open back, from behind.
- Microphones: polar pattern, on-axis response, and the bass boost close up that directional mics have.
- Room, low notes: standing waves. Above that: image sources (Allen and Berkley) for the early reflections, then a diffuse tail that follows Eyring's reverberation formula. Air absorption follows ISO 9613-1, porous panels Miki's model, and the materials are published octave-band absorption figures.
- Ears: how a head changes sound from about 400 directions, measured on a Neumann KU 100 dummy head (University of York, SADIE database), as level and arrival time at each ear. The direct sound and the first reflections use the cabinet's sound at exactly that angle and distance; later ones its average per octave. In the diffuse tail the two ears hear the same lows and unrelated highs, as they do in a real room.

## Amp feedback

Near a loud amp, its sound shakes the strings, and a held note grows into feedback. On headphones that never happens. **Amp feedback**, on the Amp page, brings it back. It is off in a new project, and in projects and rigs saved before it existed.

- Pick a note and hold it: as it dies down, an overtone takes over and sings for as long as the string rings. Bends and vibrato carry on through it. In a chord, usually one note wins.
- **Distance**, 0.5 to 6 m, is how far the guitar is from the amp. Closer is stronger, and each distance favors other overtones, so moving it changes the note that comes out.
- **Strength** is how strongly the sound shakes the strings. A distorted amp takes off easily. A clean one needs more, and a short distance. The light at the right shows how strongly it rings.
- Damp the strings and it stops within about half a second. If the string has already faded into the noise of your guitar, Solder can't tell that you damped it; the feedback then fades by itself within about four seconds. A string that dies away by itself takes the feedback with it just as gradually.

It can't run away: guitar and feedback together never reach the amp louder than you picked, and only what the guitar is playing can ring. Hum, hiss and silence don't start it. The tuner, bypass, another amp and another rig end it.

How it works: the amp's sound comes back to the guitar after the time it takes through the air and drives up to eight resonances. They follow the overtones the strings are really playing, and what they do is added to the guitar before the first pedal. Nothing is triggered or faded in: which overtone grows, and how fast, follows from the distance and from how the amp distorts. One thing is helped along: where the sound would arrive against the string's swing and hold a note back for seconds, its timing is shifted to the nearest spot where it doesn't, as a player does by taking half a step. The amp's sound is taken at its speaker output, so the cabinet, the microphones and the Output knob don't change the feedback. It was tested with synthetic strings, not compared with recordings of real feedback.

Rendering to WAV and bouncing include it. NAM training leaves it out, because a model can't hold it. While it's on, the amp is calculated in pieces of 32 samples, which takes a little more processor time and adds no delay.

On the command line: `ampFeedback=1 ampFeedbackDistance=1.5 ampFeedbackAmount=50`.

## Equalizer

![The EQ page: five points on the curve, over the spectra before and after](docs/eq.png)

The EQ page comes after the cabinet, mics and room, in stereo. Grey is the sound going in, red is the sound coming out, and black is the curve you set. Without points the sound passes untouched.

- Double-click the plot to add a peak, or pick a filter above it: peak, low shelf, high shelf, high pass, low pass, band pass or notch. There's room for ten points in any mix.
- Drag a point for frequency and gain (up to 18 dB either way) and scroll for Q. Right-click it to change its type, switch it off or remove it. Double-click it to set its gain back to 0. Arrow keys and Delete work too, and the exact values are below the plot.
- High and low pass filters fall by 12, 24 or 48 dB per octave.
- **Equalizer on** switches all of it in or out, and **Level** evens out the volume for that comparison.

The settings are saved with the project, stay when you change amps, and can be automated. The equalizer adds no delay. It plays over a NAM model as well, so switching between model and circuit stays a fair comparison. For the same reason NAM training leaves it out, and so do exported impulse responses. Rendering to WAV includes it.

On the command line: `eq1type=1 eq1freq=800 eq1gain=-4 eq1q=1.5`, up to `eq10`. Types are 1 peak, 2 low shelf, 3 high shelf, 4 high pass, 5 low pass, 6 band pass, 7 notch; `eq1slope` is 0, 1 or 2.

## Effects rack

![The Effects page: a 1176 compressor, dotted eighth tape echoes and a hall](docs/effects.png)

The Effects page comes last, after the cabinet and the equalizer. It's a studio rack, in stereo: the sound runs through the units from top to bottom. In a new project the compressor, the delay and the reverb are in the rack but switched out, and the sound passes untouched.

- **Drag** a unit by any bare spot to change the order. The arrows on its right do the same.
- **IN** switches a unit in or out. The delay and the reverb ring out.
- **x** takes a unit out of the rack, and the buttons in the empty space put it back. There is one of each, and room for four plugins. The order and what's in the rack belong to the project and to rigs.
- The **leveler**, the **tube EQ**, the **limiter** and the **tape echo** wait outside the rack until you add them. Until then they cost nothing.

### Compressor

A UREI 1176LN, solved from its schematic by the same engine as the amps. **Circuit** opens the schematic, and you can change any part, save your own version and open it again from the **...** button.

- There is no threshold: turn up **Input** for more compression and set the loudness with **Output**. Both follow the real panel, so 12 o'clock is its 24. **Attack** and **Release** are faster clockwise.
- The buttons choose the ratio. Press one, or hold Shift to press several. **All** presses all four. With none pressed the sound only passes through the amplifier.
- The needle shows how many dB it is turning the sound down. Left and right follow the louder of the two.
- The parts list and the voltages it's checked against come from [UREI's drawing](https://gyraf.dk/gy_pd/1176/1176sch.gif). The compression curves were compared by eye with UREI's published ones. Attack measures 20 to 330 microseconds and release 60 ms to 1.2 s on short peaks, against UREI's 20 to 800 microseconds and 50 ms to 1.1 s. After a loud passage it lets go more slowly, as the real one does.
- Its distortion comes mostly from the FET that turns the sound down, and from a fast release on low notes, not from the output transformer. At 1 kHz, turned down 10 dB, ours measures 0.27 % at 4:1 and 1.1 % with all buttons, against 0.25 % and 1.6 % [measured on a real one](https://doi.org/10.3390/app10072350). For more of it, press **All**, turn Release and Input up and Output down.
- The circuit's own notes say what is estimated and what is left out.

### Leveler, limiter, tube EQ and tape echo

All of them are circuits like the 1176, one for each side, with a **Circuit** button and their sources and estimates in their notes. The compressor, the leveler and the limiter can hold any of the three compressors, from the **...** button.

| Unit | What it does | Measured here |
| --- | --- | --- |
| Teletronix LA-2A | Smooth leveling with a light cell. Turn up **Peak Reduction**, then **Gain** | 41 dB of gain (Teletronix: 40), lets go of half in about 60 ms and of the rest in seconds |
| Fairchild 670 | Turns down with its tubes' own gain. **DC Threshold** goes from gentle to firm, **Time Constant** from quick to slow | 10 dB more in bring 4 to 7 dB more out when gentle, less than 3 when firm |
| Pultec EQP-1A | Coils, capacitors and a tube amplifier. **Low Boost** and **Low Atten** work together | 0.5 dB below unity with its knobs at zero, 3 dB down at 20 kHz |
| Maestro Echoplex EP-3 | One head that slides along the tape | Repeats feed themselves from about 9 on Echo Sustain |
| Binson Echorec T7E | A magnetic drum with four heads, 75 ms apart, in 12 combinations | Repeats feed themselves from about 7 on Swell |
| Roland RE-201 Space Echo | Three heads, 69 to 489 ms, with bass, treble and a spring reverb | Repeats feed themselves from about 6 on Intensity |

- Changing the time of a tape echo bends the pitch of what is on the tape.
- They follow [Teletronix's drawing of 1965](http://www.steampoweredradio.com/), [Gyraf's Pultec drawing](https://gyraf.dk/), Fairchild's manual of the 660, Roland's and Maestro's service notes (archive.org) and [Effectrode's Echorec drawing](https://www.effectrode.com/). The Fairchild's 6386 tube uses Peter Raffensperger's published equation (DAFx 2012).
- Estimated where no source had it: most transformers, the tape's levels and wear, the LA-2A's light cell and Limit switch, and how the Fairchild's DC Threshold is wired.
- `tools/make_rack.py` draws them. On the command line: `leveler=1 "Peak Reduction=5"`, `tapeEcho=RE-201 Mode=8`, `rack=limiter,tapeEcho`.

### VST plugins

**+ VST plugin** in the empty space at the bottom puts a VST3 effect from this computer in the rack, up to four of them. Like the other units they can be dragged, switched with **IN** and taken out.

- The list shows what is in the usual VST3 folders (on a Mac `/Library/Audio/Plug-Ins/VST3` and the same in your home folder), by file name. Nothing is scanned: a plugin is only started when you choose it. **Choose a file...** takes one from somewhere else.
- **Open** shows the plugin's own window. **Mix** blends it with the sound before it. **Change...** puts another one in its place.
- Projects and rigs keep the plugin and its settings. On a computer without that plugin, the sound goes past it, the settings are kept, and **Try again** looks for it after you install it.
- A plugin that delays the sound says by how much. The DAW is told, so its tracks stay in time, but you feel it when you play.
- Plugins follow the DAW's tempo and position. In the app they follow the tempo of the delay.
- If Solder crashes while it starts a plugin, it leaves that plugin out the next time, and offers to try again.
- Only VST3 effects in stereo or mono: no instruments, older VST2 plugins or Audio Units. Their knobs can't be automated from the DAW, only **IN** and **Mix**. A plugin runs inside Solder, so if it crashes, Solder does too.
- On the command line: `plugin="Plugin name"` or `plugin=file.vst3`.

### Delay and reverb

- **Digital** repeats exactly what it hears. **Tape** loses highs and saturates a little with every repeat, wavers as much as **Wow, flutter** says, and slides in pitch when you change the time.
- **Follow the tempo** sets the time as a note length, from 1/16 to 1/2, dotted and triplet too. The tempo comes from the DAW. In the app, or if the DAW gives none, set **Tempo** or press **Tap** in time. Without it, set the time in milliseconds, or drag the first repeat in the plot.
- **Ping-pong** sends the repeats left and right in turn. **Low cut** and **High cut** act on every repeat, so each one is thinner than the last.
- **Plate** is dense from the start. **Hall** has early reflections and builds up more slowly. **Decay** is the time to fall by 60 dB, and **Damping** makes the highs die sooner.
- **Impulse response** plays a recorded reverb. Choose **Load file**, or drop a WAV, AIFF or FLAC on the page: mono, stereo, or four channels for true stereo (left to left, left to right, right to left, right to right), up to 10 seconds. It is saved inside the project, so the project still opens without the file.
- **Mix** leaves the dry sound at full level up to 50 %, and lowers it above that. At 100 % you hear only the effect.

NAM training and exported impulse responses leave the whole rack out. Rendering to WAV includes it.

On the command line: `compressor=1 Input=4 Output=8 20:1=10 4:1=0` for the compressor and its knobs, `rack=delay,compressor` for what is in the rack from top to bottom, `delay=1 delayType=1 delayTime=420 delayFeedback=40 delayMix=30`, or `delaySync=1 delayNote=5 delayBpm=120` for a dotted eighth, and `reverb=1 reverbType=1 reverbDecay=2.8 reverbMix=30`. `delayType` is 0 digital or 1 tape. `reverbType` is 0 plate, 1 hall or 2 impulse response, and `reverbir=hall.wav` loads one. `delayNote` counts from 0: 1/16, 1/8 triplet, 1/16 dotted, 1/8, 1/4 triplet, 1/8 dotted, 1/4, 1/2 triplet, 1/4 dotted, 1/2.

## Tuner

![The tuner: an A string nine cents flat](docs/tuner.png)

**Tuner** in the bottom bar, or `T`, opens the tuner over any page and mutes the sound. Close it, press `T` or `Esc`, or choose a page, and the sound comes back.

- It hears the guitar as it comes in, before the Input knob, the pedals and the amp, so their settings don't matter. It covers a five-string bass's low B up to a guitar's 24th fret, in any tuning.
- Green is within 2 cents. **A4** sets the reference pitch, 430 to 450 Hz, and is remembered for this computer.
- The amp keeps running silently, so nothing has to warm up again. Files are never rendered muted, and a project saved with the tuner open doesn't open silent.

On synthetic plucked strings, with overtones as sharp as a stiff string's, it is within 1.5 cents, and closer on all but the lowest notes.

## Tolerance and wear

![The Parts page: one particular JCM800, with its parts ranked by effect on the sound](docs/parts.png)

The schematic says 100k, but the resistor in a given amp measures 97k or 108k. The Parts page turns the drawing into one particular amp:

- **Tolerance** spreads every part around its drawn value by the tolerance typical of its type. 5 is as made, 10 is twice that.
- **Wear** is age: electrolytics lose capacitance and gain resistance, coupling capacitors leak, carbon resistors drift up, and tubes lose emission.
- **Unit number** picks the amp. The same number always gives the same parts, and it's saved with the amp.
- **Find what matters** plays a test phrase through the amp once per part and ranks the parts by how much each one changes the output. Click a row to see the part on the schematic.

The spread and ageing figures are typical values for each kind of part, not measurements of a particular amp.

## Comparing with a NAM model

![The NAM page, comparing a trained model with the circuit](docs/nam.png)

The NAM page plays a `.nam` file next to the live circuit, in the app and in the plugins. **Circuit** and **NAM** switch between them (`B` on the keyboard), and **Difference** plays the circuit minus the model at its true level. Volume and timing are lined up automatically, and the page shows the current error.

It plays every architecture NeuralAmpModelerCore supports, A1 and A2, with a choice of the full or lite network for A2 files. If the audio device doesn't run at the model's sample rate (usually 48 kHz) the model is converted, and Difference is switched off because the two no longer line up exactly.

## Training NAM models

**Train NAM** in the standalone app turns the current amp, pedals, or both, with their knobs as they are, into a [Neural Amp Modeler](https://github.com/sdatkinson/neural-amp-modeler) A2 file. The one `.nam` file holds both the full and the lite network. The app keeps playing while it trains.

1. It makes a three-minute training signal (sweeps, noise at several levels, and synthesised guitar playing from a whisper to full scale) and plays it through the amp offline.
2. It fits both networks with the official A2 recipe: same networks, loss and optimiser. The learning rate follows a cosine curve instead of a slow exponential decay.
3. neural-amp-modeler's own code writes the file, including input calibration, so NAM players that support it can match levels.

When it finishes, a report shows how far each network is from the circuit on a riff it wasn't trained on: error (ESR), level and spectrum differences, how much the error drifts over time, and the typical and worst moments drawn over the real output. **Compare with the circuit** loads the new model on the NAM page.

On Apple silicon the training loop runs on MLX, Apple's array framework: the data stays in unified memory and each step is compiled into one GPU graph. The trainer times two ways of computing the dilated convolutions and keeps the faster one. Elsewhere it uses PyTorch (CUDA or CPU). `nam/train_nam.py` has both.

The first run downloads its tools (a private Python 3.12, neural-amp-modeler, PyTorch, MLX), about 1 GB, to `~/Library/Application Support/Solder/nam-tools`. Delete that folder to remove them. **Capture** chooses what goes into the model: the amp, amp and cabinet, the pedals alone, pedals and amp, or everything. "Amp only" is the usual way to use NAM with an impulse response. The file records which one it is, so players can tell.

It also runs without the app window:

    nam/run_trainer.sh ~/solder-nam nam/train_nam.py --solder ~/Applications/Solder.app/Contents/MacOS/Solder \
        --amp "JCM800" --set Preamp=6 Master=4 --name "JCM800 crunch" --out ~/Documents

## How it works

The whole amp is one system of equations, solved with the methods SPICE uses: modified nodal analysis, trapezoidal-family integration, Newton-Raphson at every sample (about 96 kHz by default). To make that real time, the linear part of the circuit is reduced in advance to a small matrix seen from the nonlinear devices, and only the devices that are conducting take part in each solve. Turning a knob is a low-rank update of that matrix. Because nothing is split into blocks, effects such as supply sag, grid blocking, feedback, speaker loading and bias-shift tremolo come out of the circuit itself.

**Split simulation** is a switch on the amp panel, off by default, for amps that can be cut in two. So far those are the Mark IIC+ and the Peavey 5150. The preamp and the power amp are then solved as two smaller systems, which takes about a third less processor time (36 % of a core instead of 58 % on an M5 Max, driven hard) and adds no delay. In the Mark IIC+ the cut is where the parts hardly load each other: the coupling capacitor after the EQ's op-amp, and the 5.6k resistor feeding the preamp's supply. The preamp still sags with the power amp, one sample late. The difference from the full simulation is 60 dB or more below the signal with parts as drawn, and 54 dB or more for a worn amp. A line in the amp's file, `split C66 R85`, names the two parts. If you change the circuit so that the halves are joined some other way, the full simulation plays instead.

The 5150 has no such place, so it is cut at a resistor (`split R7 R61`) and the current the power amp draws is passed back to the preamp, extrapolated by one sample. That saves about a quarter. The difference from the full simulation is 48 dB below the signal at 96 kHz, less than a 1 % change of that resistor makes, and 35 dB below at 48 kHz. The other heavy amps, the Dual Rectifier among them, have no cut that saves enough to be worth it.

- Pedals run the same way, each as its own system, and hand their output voltage to the next.
- Tubes: Koren-type equations with grid current, screen current and interelectrode capacitance, fitted to data sheets. The 12AX7, 12AU7, 6V6, 6L6, 5881, EL84, EL34, 6550 and KT66 are also fitted to published distortion, alone and (all but the preamp tubes and KT66) in push-pull; `solder_tests` checks most of them. No distortion figures were found for the 12AT7, 12AY7, 12BH7, 5751, 6SL7, 6SN7 and KT88. `solder_harmonics` lists the overtones of any amp file.
- Op-amps: gain-bandwidth, slew rate and output swing from datasheets. The RAT's LM308 is as slow as the real one (1 MHz, 0.3 V/us). Transistors: Ebers-Moll; JFETs: square law.
- Transformers: turns ratio, magnetising and leakage inductance, winding resistance and capacitance, core saturation.
- Power supply: mains sine, one power transformer whose primary resistance is shared by the high-voltage and bias windings, winding resistance, vacuum rectifier, filter capacitors, ripple. A loud chord pulls down the high voltage and, a little, the bias. The JC-120's power amps are simplified, but their rails sag through a resistance into the filter capacitors.
- Variac: the **Variac** knob on the amp panel (host parameter `variac`, also on the command line, such as `variac=90`) sets the mains voltage. On a 120 V line, 120 V is normal for every amp here, British ones included. The heaters are on the same transformer: the cathodes cool or warm over several seconds, which shifts the tubes' grid voltage and limits the current power tubes and rectifiers can give. Pedals and supplies drawn as a fixed DC voltage don't follow, unless you set "When the Variac turns" to "follows" on that part.
- Power line: two switches beside the Variac. **120 V / 240 V** is what the amp is wired for, like the voltage selector on a real transformer: at 240 V the Variac goes from 120 to 280 V with 240 as normal, and the amp sounds the same, because each turn of the transformer still gets the same voltage. **50 Hz / 60 Hz** sets every supply drawn at either frequency: at 50 Hz the capacitors are topped up less often, so the ripple is about a fifth larger and hums at 100 Hz instead of 120. Both are saved with the project and stay as they are when a rig loads. Host parameters `lineVoltage` and `lineFrequency`; the host parameter `variac` is always stored for a 120 V line and shown for yours. On the command line: `line=240 hz=50 variac=200`.
- Speaker: the amp drives the speaker and box chosen on the Cabinet page, with their resonances, the coil's eddy currents (impedance rising as f^0.7), a cone that strains at the end of its travel, and a coil that warms up and pushes back harder. Pushed hard, the cone also breaks up roughly in the mids and highs: nine bending resonances that stiffen as they bend, fitted to the harmonics Manfred Zollner measured on a Celestion Vintage 30 and Blue at 10 V, within 4 dB from 300 Hz to 2.5 kHz. Played loud, the model stays within 0.3 % of a separate solution of the speaker's equations. The speaker's resistance stays as drawn, as if the cabinet were wired to match. For a fixed load, set "Everything but resistance from" to "as drawn" on the speaker part; amps and projects saved before this keep theirs. Spring reverb: transducer coils in the circuit, springs as a dispersive delay model.
- Optocoupler (Deluxe Reverb tremolo): a neon lamp that strikes at one voltage and goes out at a lower one, and a light-dependent resistor that reacts in milliseconds and recovers ever more slowly in the dark.
- Volume chip (NS-2): the output current is the input current times the control voltage, with the gain, the end of its range and the output swing from the data sheet.
- Delay chip (JC-120 chorus): a bucket brigade that passes the signal on with every tick of a clock, and the slow oscillator that moves the clock is part of the circuit.
- Stereo: an amp can have a second output for the right speaker. The JC-120 plays its dry signal through the left speaker and the chorus through the right one, and each cabinet microphone hears both from where it stands. The room microphone gets the two mixed. Pedals and NAM models have one output, so next to a NAM model the amp is mixed to mono.

## Accuracy

`tests/compare_spice.py` compares the engine with ngspice; `tests/unit_tests.cpp` checks operating points against Fender's published voltages, `tests/supply_tests.cpp` checks supply sag and the Variac, and `tests/plugin_tests.cpp` tests the plugin itself: saved sessions, undo, the drawing board, bypass, sample rates and buffer sizes, cabinets, the equalizer, the delay and reverb, the tuner and damaged files. Results from the build this was shipped with:

- Against ngspice at 96 kHz: 0.004 to 0.02 % RMS error for 110 to 440 Hz tones, clean to fully driven; 1.5 % for a 3 kHz tone in heavy overdrive (0.34 % at 192 kHz).
- JCM800, AC30, 5F8-A and S.I.R. amps against ngspice at 96 kHz: 0.001 to 0.07 % RMS error (220 or 330 Hz tones).
- Mark IIC+ against ngspice at 96 kHz: 0.02 % RMS error on the rhythm channel, 0.03 % on the lead channel. The Dual Rectifier is the heaviest amp to run and the Mark IIC+ comes next, at about a quarter more work than the S.I.R. Marshall.
- Soldano SLO-100: the five supply voltages on the drawing and five published preamp plate voltages all come out within 5 %. Against ngspice at 96 kHz: 0.16 % RMS error on the Normal channel, 0.36 % on Overdrive. It takes about as much work to run as the Mark IIC+.
- 5150, Twin Reverb, DC-30 and Dual Rectifier against ngspice at 96 kHz: 0.003 to 0.1 % RMS error on every channel, except 0.2 % on the Twin's Vibrato channel.
- Dumble, Express, Ecstasy and VH4 against ngspice at 96 kHz: 0.005 to 0.05 % RMS error on every channel.
- Dumble: all 15 voltages checked are within 5 % of the ones measured in the real amp. VH4 and Ecstasy: supplies within 2 % of the drawings; the Ecstasy's were set to them, because its filter parts aren't drawn. Express: set to about 410 V and -30 V, the published figures.
- Twin Reverb: supplies and bias within 2 % of Fender's printed voltages, preamp and phase inverter plates within 5 %. DC-30: all six supply voltages within 3 % of the drawing. Dual Rectifier: all 13 supply, bias and plate voltages checked are within 5 %. Peavey's drawing has no voltages, so the 5150's supply and bias were set to what owners measure (487 V and -55 V).
- Bassman 5F6-A, JTM45, 1987, DR103 and OR120 against ngspice at 96 kHz: 0.01 to 0.11 % RMS error.
- Bassman 5F6-A and JTM45: supplies, plates and bias within 10 % of the voltages on their drawings, leaving out two readings: the Bassman's phase inverter cathode, 26 % higher than drawn, and a JTM45 bias figure of 10.5 V, too low for KT66s at these voltages.
- Hiwatt DR103: second stage plate 19 % and first stage plates 38 % above the drawing's figures. The bias is set to -42 V on purpose, not the drawing's -38 V, at which the modelled output tubes idle above their rating. The 1987 and OR120 drawings give no voltages to check.
- JC-120 against ngspice at 96 kHz, chorus and reverb off: 0.03 % RMS error clean, 0.06 % with its distortion on. The delay chip and the reverb springs aren't SPICE parts, so those two are checked on their own.
- Super Reverb, AC15, BE-100 and Thunderbolt against ngspice at 96 kHz: 0.006 to 0.034 % RMS error on every channel, except 0.2 % on the Super Reverb's Vibrato channel.
- Silver Jubilee, Supergroup and Model T against ngspice at 96 kHz: 0.005 to 0.05 % RMS error. Model T: within 5.4 % of Sunn's printed voltages at all 15 points.
- Super Reverb: supplies and bias within 2 % of Fender's printed voltages, preamp and phase inverter plates within 10 %. AC15: supplies within 4 %, the other stages checked within 18 %. Thunderbolt: supplies within 2 %, except the first stage's, 14 % high. The BE-100's drawing has no voltages, so its supply and bias are set to what owners report (about 470 V and 35 mA per output tube).
- Two-Rock Signature '83 against ngspice at 96 kHz: 0.005 to 0.033 % RMS error, clean, lead and 35 W. The main supplies are within 2 % of those an owner measured in a sister amp, the mixer's within 8 %, and the plates within 5 % of the netlist it is drawn after. Its tone controls and switches follow that netlist within 0.4 dB from 50 Hz to 6.4 kHz, after taking out a constant 1 dB.
- JMP-1 against ngspice at 96 kHz: 0.03 to 0.08 % RMS error on its four channels, with every op-amp's full model on the ngspice side.
- Tone King Imperial against ngspice at 96 kHz, reverb off: 0.009 to 0.09 % RMS error on both channels, 0.013 % with the tremolo running. Its supplies and output tubes were set to what a builder of the circuit reports, and come out within 4 %.
- Pedals against ngspice at 96 kHz: 0.05 to 0.2 % RMS error, and 0.6 to 0.7 % for the RAT and Fuzz Face at full distortion. The Klon, ODR-Mini 2, Rangemaster and Schaffer: 0.004 to 0.3 %, and 1.5 % for the Schaffer with its limiter working hard. The NS-2: 0.3 % open, and 0.9 % while it is only partly open.
- Rangemaster bias: collector at -6.8 V, where the published target is about -7 V.
- Fuzz Face bias: Q1 at -0.6 V and Q2 at -4.9 V, where the published targets are -0.5 to -0.7 V and about -4.5 V.
- Supply sag against published measurements of Marshall transformers and rectifiers: a 50 W 1987 has 201 ohm of supply resistance (measured on a 1970 transformer: 203), a JTM45 with its GZ34 348 ohm (333). The JCM800 falls from 466 to about 420 V flat out; owners of 100 W Marshalls report 425 V or lower.
- Twin 5F8-A: supplies, bias and stage voltages within 5 % of the figures on Fender's schematic.
- '65 Deluxe Reverb AB763 against ngspice at 96 kHz: 0.01 % (Normal channel), 0.17 % (Vibrato channel), 0.9 % with the tremolo running. All 25 factory voltages checked are within the +/-20 % Fender allows: supplies, output tubes and bias within 3 %, preamp and phase inverter plates within 10 %, cathodes within 18 %.
- Vox AC4: with the main supply set to its printed 270 V, the other six voltages on the drawing come out within 7 %. Against ngspice at 96 kHz: 0.01 to 0.04 % RMS error.
- Princeton AA964: all 15 factory test voltages within 7 % (Fender specifies +/-20 %).

That shows the equations are solved correctly and the DC conditions are right. It has not been compared with recordings of a real amp.

Known limits:

- The factory drawings don't give transformer internals. Those values are estimates (usually parts T1, T2, T3), and so are the reverb tank, the Deluxe Reverb's optocoupler, bias tap and speaker, the Champ's HT voltage and speaker, the AC4's speaker and winding voltage, and the 1987's and OR120's high voltage and bias. In the pedals, the ODR-Mini 2's bass parts, the Rangemaster's transistor gain and the Schaffer's optocoupler and output chip are estimates too; the optocoupler reacts faster than its data sheet says.
- The NS-2 is drawn without its Send and Return loop, Mute mode and lights. How sharply its zener diode limits the listening circuit is an estimate.
- The Express is one of several circuits in circulation, and Trainwreck changed values from amp to amp. The Ecstasy joins two owners' drawings. The VH4 has one set of tone controls instead of four identical ones, EL34s instead of KT77s, and one larger supply capacitor (C40), without which it howls with channel 4's Gain and Volume on 10. The Dumble's internal trimmer settings are a guess.
- The Two-Rock follows one author's reconstruction. No measurements of number 83 itself are published, and the author checked only the clean 50 W channel, against a commercial plugin. That netlist's 6L6GC has about twice the data sheet's transconductance (11 mS at 47 mA); Solder keeps its own 6L6GC, so its power amp has less gain and less feedback than the author's simulation.
- The JMP-1 is only the preamp, played straight into the cabinet. Marshall's drawing gives no high voltage, so its transformer is set to 160 V, one owner's figure. The volume chips are drawn as potentiometers with the steps of their data sheets smoothed out, and the M5201 op-amps as 4558s. As drawn, Bass shift would take bass away from the clean channels, while Marshall's handbook says it adds it; the preset follows the handbook. The MIDI, effects loop and speaker-emulated outputs are left out.
- The Tone King Imperial MK II is drawn after its predecessor and has no attenuator. Its reverb has a 220k resistor across the springs that isn't on the drawing, and its speaker is a stand-in.
- The JC-120's power amps are simplified and how far their rails sag is an estimate. How its delay chip's clock follows the control voltage is calculated from the clock chip's timing parts, not measured.
- Published winding resistances were found for the 50 W Marshalls, the JTM45, the Deluxe Reverb and the Twin Reverb's high-voltage winding. The other amps' are scaled from those by the current they deliver, so how much they sag is an estimate. The heaters' response to the Variac follows textbook figures for oxide cathodes; its time constant (6 s) and the power tubes' emission limit are estimates.
- Pedals don't load each other or see the amp's input impedance, except where a drawing includes the load.
- The Celestion models follow the makers' published response charts, read off by eye. Their moving mass, inductance, damping and cone travel are estimates. The EVM12L uses published Thiele-Small values and the chart of the EVM12L Classic, which has the same values; the Black Label's own chart wasn't available.
- The Jensen P12R, C12N and C15N and the Eminence B810 use the makers' data sheets for everything but the cone travel and shape. They are today's speakers: the B810 stands in for the CTS speakers of an early SVT cabinet, and the C15N for the C15P, neither of which has published data.
- Cone break-up is measured for two Celestions only. The others follow from their magnet strength and moving mass, as if their cones were built alike. The EVM12L is set to bend 40 % less, an estimate.
- The cabinets are models, not measurements, and haven't been compared with recordings. The speaker models are corrected by up to about 10 dB towards typical published curves, and the microphone curves are drawn by hand from memory of the makers' charts. They are not data for one speaker or microphone. A good measured IR may still sound more real.
- The room is an empty box with flat walls, and a microphone doesn't disturb the sound around it.
- In the room you hear with a dummy head's ears, not your own, and the sound turns with you when you move your head, because nothing tracks it. Some people will hear the amp too close, or confuse front and back; turning a little away from the amp helps. It assumes headphones tuned like most, for ordinary recordings, and hasn't been compared with a real room.
- Listening in the room takes about 1.6 % of a core at 48 kHz on the test machine, and twice that with a stereo amp. With 64-sample buffers single buffers can take 15 % of the time there is, or 30 % at 96 kHz.
- Two close mics and a stereo room mic in a large, bright room take about 2.5 % of a core at 48 kHz on the test machine, and 15 % at 192 kHz. With 64-sample buffers at 192 kHz single buffers can still take 70 % of the time there is, before the amp is added; use 256 there.
- The compressor takes about 11 % of a core at 48 kHz on the test machine, and about 20 % when left and right differ, since each side then has its own circuit. It runs at the host's rate without oversampling, and its output stage never runs out of voltage.
- The delay and reverb take at most 0.6 % of a core at 48 kHz each on the test machine, and a 3-second stereo impulse response about 2 %. At 96 kHz with 64-sample buffers, a single buffer of a long impulse response can take more than half of the time there is; use a larger buffer there. The tape delay and the reverbs aren't models of particular units.
- Not modelled: switching on from cold, wall outlets that sag, the extra magnetizing current of a power transformer on 50 Hz (one made only for 60 Hz would run hot), transformer hysteresis, tube noise, even harmonics from a speaker's long low-note travel, the half-frequency tones some speakers make, a speaker coil whose inductance changes as it moves, a magnet that warms up over a long set.

## Files

`core/` simulation engine (no dependencies) | `plugin/` plugin and UI | `app/` standalone and signal generator | `presets/` amps | `pedals/` pedals | `rack/` studio gear | `rigs/` ready-made rigs | `ai/` what the AI page tells the model | `nam/` NAM trainer | `tools/` scripts that made the presets and pedals, tube fits and demo riff | `tests/`

## Licences

Copyright 2026 guidefreitas. Solder's own code, amp and pedal files and documentation are licensed under the [Apache License 2.0](LICENSE). The third-party parts below keep their own licences.

The finished app and plugins also contain JUCE. Unless you hold a commercial JUCE licence that covers your use, a build you distribute has to follow the AGPLv3 as a whole, which includes offering its complete source. Apache 2.0 code may be combined with AGPLv3 code in this way.

NAM export uses [neural-amp-modeler](https://github.com/sdatkinson/neural-amp-modeler) by Steven Atkinson (MIT), downloaded at first use. NAM playback uses his [NeuralAmpModelerCore](https://github.com/sdatkinson/NeuralAmpModelerCore) (MIT) with [Eigen](https://eigen.tuxfamily.org) (MPL 2.0) and [JSON for Modern C++](https://github.com/nlohmann/json) (MIT). Built on [JUCE](https://juce.com) 9, which is dual-licensed: AGPLv3 or a commercial licence. The demo guitar is from [DryGuitarSamples](https://github.com/mikeoliphant/DryGuitarSamples) by Mike Oliphant ([CC BY 4.0](https://creativecommons.org/licenses/by/4.0/)), edited: see `assets/LICENSE-demo-riff.txt`. The head in `core/HeadData.inc` is made from the [SADIE database](https://www.york.ac.uk/sadie-project/database.html) of the University of York's Audio Lab (Apache License 2.0, [doi 10.3390/app8112029](https://doi.org/10.3390/app8112029)); `tools/make_head.py` says what was changed. Fonts: Barlow and IBM Plex Mono (SIL Open Font License, texts in `assets/`). Fender, Princeton, Champ, Twin, Bassman, Marshall, JCM800, Hiwatt, Orange, Mesa/Boogie, Mark IIC+, Vox, AC30, AC4, Ibanez, Tube Screamer, Boss, ProCo, RAT and Fuzz Face are trademarks of their owners, and Slash is the guitarist's name; all are used only to identify the circuits being modelled. This project isn't affiliated with or endorsed by any of them.
