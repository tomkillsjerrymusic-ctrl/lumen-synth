# Lumen

A hybrid wavetable + additive synthesizer plug-in (VST3 and standalone, for Windows and Linux).
Every oscillator can switch between a **Wave** view and a **Spectral** (partials) view.

Status: **v0.6.0 beta**: 3 oscillators (Wavetable, Additive or Resynth, with a Spectral switch), 2 filters,
3 envelopes, 2 LFOs (free or tempo-synced), 8 macros, a 16-cable modulation patch bay, Poly / Mono / Legato with glide,
effects rack with convolution reverb, a looper, arpeggiator and 16 factory presets. See `research/` for the full design.

**Layout** (the window scales as one piece; drag the corner)
- **Header:** presets, page tabs, sounding voices, output meter, Master.
- **Macro rail** (left, every page except Easy): 8 macro knobs. Drag an **M1-M8** handle onto any knob
  to assign it; double-click a name to rename.
- **Synth:** everything for the sound on one page.
  - **Osc A / B / C:** each has its own display (drag it to move through the wavetable, drop a sample on it
    in Resynth mode), tuning boxes (drag up / down), unison with **Width**, and the spectral tools.
    Controls with no effect in the current mode are greyed out.
  - **Filter 1 / 2:** drag in the response curve (left / right = cutoff, up / down = resonance). **Routing** below.
  - **Modulators:** one tab per source with a live thumbnail. Drag a coloured tab name
    (FILTER ENV, MOD ENV, LFO 1, LFO 2) onto any knob to assign it. Envelopes: drag the three points.
    LFOs: **Sync** locks the cycle to the host tempo (4 bars ... 1/16, triplets, dotted).
  - **Voice:** Poly / Mono / Legato, **Glide**, Pitch, bend range, quick arpeggiator controls, VEL and MW chips.
  - **Alt+drag** a knob to change modulation depth, **right-click** to list or remove its modulation.
    Hover a knob to read its value.
- **FX:** ten cards: Distortion, EQ, Chorus, Phaser, Delay (tempo-synced,
  ping-pong), Reverb, Convolution, Compressor, Looper and the Arpeggiator (Up / Down / Up-Down / Random / As Played,
  1-4 octaves, gate). Each card has its own colour, a power button and a live display drawn from
  its knobs: the distortion shaper, the real EQ curve, the compressor's transfer curve, delay taps,
  the arpeggiator's step pattern. A card glows and animates while it is on; the delay pulse and the
  arpeggiator playhead move at the host tempo.
- **Patch:** the modulation matrix as a patch bay. Sources (LFOs, envelopes, velocity, mod wheel,
  macros) have output jacks along the top; every modulatable parameter has an input jack.
  Drag from jack to jack to plug a cable (16 available), drag a plugged input away to move it
  or drop it in space to unplug, and use the mouse wheel on an input to change the amount.
  The cable list below gives exact amounts. It is the same modulation as the rings on the knobs:
  either view edits the other.
- **Easy:** big spectrum / wavetable display and the 8 macros only.
- **Bottom:** pitch-bend and mod wheels, keyboard.

**Wavetables (17):** Basic Shapes, Pulse Width, Formant Sweep, Harmonic Build, Vowels, Hollow,
Resonant Sweep, Comb Sweep, Drawbars, Double Saw, Octaves, Glitter, Sync Sweep, FM Ladder, FM Metal,
Fold, Digital Steps. Each has 32 frames to morph through with **Position**. The mouse wheel on the
table box steps through them.

**Presets:** use the bar in the header (`<` `>`, click the name for the list, **Save** for your
own). User presets are stored in `%APPDATA%\Lumen\Presets`. The factory presets are also the
plug-in's host programs.

**Resynthesis:** set an oscillator's Mode to **Resynth** and drop a WAV / AIFF / FLAC / Ogg file
on that oscillator's display (or click **Load...**). Lumen detects the pitch (the root note) and
analyses up to 255 harmonics over time; the keyboard then plays the sample as an instrument.
**Pos** = start point, **Speed** = how fast it moves through the sample (0 = frozen), **Playback**
= Once / Loop. All spectral tools work on samples too. The analysis is saved inside your project
and presets, so it still works if the file moves.

**Spectral tools** (per oscillator): additive harmonics / tilt / even level, Spectral Filter
(LP, HP, BP, Comb, Formant; tracks the note), Stretch (bell-like partials), Blur (slow, smeared
spectral motion), Harmonize (octave and fifth layers). Harmonic spectra are baked into a
band-limited wavetable with one inverse FFT (only when something changes), so unison stays cheap;
stretched spectra use a shared bank of 96 sine oscillators.

![Lumen synth page](research/lumen-m7-synth.png)

![FX page](research/lumen-fx-cards.png)

![Patch bay](research/lumen-patch-bay.png)

**Convolution reverb:** six built-in spaces (Room, Hall, Cathedral, Plate, Spring, Reverse),
generated at your project's sample rate, with Pre-Delay, Tone and Mix. **LOAD IR** loads your own
impulse response (WAV / AIFF / FLAC / Ogg, up to 10 s) and selects **User IR**. Projects and presets
remember the file's location, not its audio: if the file moves, User IR falls back to the Hall.

**Looper:** switch it on, choose a **Length** (1 to 8 bars at the host tempo) and press **REC**.
Play: the first pass records, then the loop plays back. REC again overdubs on top; **CLEAR** erases.
Switching the looper off silences it but keeps the loop. It records Lumen's output after the
effects, holds up to 32 seconds, and is not saved with the project.

![Resynthesis](research/lumen-m4-resynth.png)

## Build (Windows)

Requirements: Visual Studio 2022 (or Build Tools) with the C++ workload, CMake ≥ 3.22, Git.
JUCE is downloaded automatically on first configure.

```bash
cmake -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```

Tests (offline render + sanity checks, writes `build/render-test.wav`):

```bash
build/LumenRenderTest_artefacts/Release/LumenRenderTest.exe
```

Off-screen UI screenshot: `LumenRenderTest.exe --screenshot out.png [page 0-3] ["Factory Preset Name"]` (use `fxdemo` as the name to switch every effect on for the FX page, page 2)

Plug-in validation: download [pluginval](https://github.com/Tracktion/pluginval) into `tools/pluginval/`, then
`tools/pluginval/pluginval.exe --strictness-level 5 --validate build/Lumen_artefacts/Release/VST3/Lumen.vst3`

Release package (build, run all tests, zip in `dist/`, plus an installer if
[Inno Setup 6](https://jrsoftware.org/isinfo.php) is installed):

```bash
powershell -ExecutionPolicy Bypass -File scripts/package.ps1
```

Outputs:
- `build/Lumen_artefacts/Release/VST3/Lumen.vst3`: copy to `C:\Program Files\Common Files\VST3\` to use in your DAW
- `build/Lumen_artefacts/Release/Standalone/Lumen.exe`: runs without a DAW

## Build (Linux)

Requirements: GCC or Clang with C++20, CMake ≥ 3.22, Git, and the JUCE dependencies. On Debian / Ubuntu:

```bash
sudo apt install build-essential cmake pkg-config libasound2-dev libjack-jackd2-dev \
  libfreetype6-dev libfontconfig1-dev libx11-dev libxcomposite-dev libxcursor-dev \
  libxext-dev libxinerama-dev libxrandr-dev libxrender-dev libgl1-mesa-dev
```

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
```

Or build, test and package in one go (writes `dist/Lumen-<version>-linux-<arch>.tar.gz`): `scripts/package.sh`

Outputs:
- `build/Lumen_artefacts/Release/VST3/Lumen.vst3`: copy to `~/.vst3/` to use in your DAW (Reaper, Bitwig, Ardour, ...)
- `build/Lumen_artefacts/Release/Standalone/Lumen`: runs without a DAW (ALSA or JACK)

The tests run headless with `xvfb-run build/LumenRenderTest_artefacts/Release/LumenRenderTest`.
Every push is built and tested on Ubuntu 22.04 by the "Linux build" GitHub Action, which keeps the packaged build as an artifact.

## Roadmap

| Milestone | Content |
|---|---|
| M0 ✅ | Project skeleton, parameters, state save/load, placeholder voice |
| M1 ✅ | Wavetable oscillators ×3, 2 filters, envelopes, LFOs |
| M2 ✅ | Drag-and-drop modulation, mod rings on knobs, hero display, mod matrix |
| M3 ✅ | Additive oscillator, Wave ⇄ Spectral toggle, spectral strip |
| M4 ✅ | Audio resynthesis (pitch detection, harmonic analysis, playhead) |
| M5 ✅ | FX rack, arpeggiator, Easy page, macros, presets |
| M6 ✅ | Beta: parameter freeze, CPU tuning, pluginval strictness 10, release package |
| M7 ✅ | UI overhaul (one-page Synth layout, per-oscillator displays, filter curves, envelope editor, macro rail, wheels, meter), Mono / Legato + glide, unison width, LFO tempo sync |
| M8 ✅ | Patch bay view of the modulation matrix, convolution reverb, looper |

## Compatibility promise (since v0.4.0)

Parameter IDs, ranges and choice orders are frozen (`tests/parameters.snapshot`), so projects
and presets saved with v0.4.0 keep loading correctly in later versions. The test suite fails
if a change would break that. New parameters may be added; choice lists may only grow at the end.

## Performance (v0.4.0, 48 kHz, 16 voices held)

| Preset | CPU (one core) |
|---|---|
| Glass Bells | ~2 % |
| Formant Choir | ~6 % |
| Reese Growl / Super Saw Lead | ~7-8 % |
| Frozen Air | ~9 % |
| Blur Pad | ~14 % |

## License

GPLv3, see [LICENSE](LICENSE). JUCE is used under its GPLv3 option.
A commercial edition may be offered later; see [CONTRIBUTING.md](CONTRIBUTING.md).

VST is a registered trademark of Steinberg Media Technologies GmbH.
