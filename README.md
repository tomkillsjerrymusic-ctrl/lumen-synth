# Lumen (working title)

A hybrid wavetable + additive synthesizer plug-in (VST3, Windows first).
Every oscillator can switch between a **Wave** view and a **Spectral** (partials) view.

Status: **v0.4.0 beta**: 3 oscillators (Wavetable, Additive or Resynth, with a Spectral switch), 2 filters,
3 envelopes, 2 LFOs, 8 macros, 16-slot mod matrix, effects rack, arpeggiator and 16 factory presets.
See `research/` for the full design.

**Pages**
- **Easy:** big spectrum / wavetable display and 8 macro knobs (double-click a name to rename).
- **Main:** oscillators, spectral strip, filters, envelopes, LFOs. Drag a coloured source chip
  (LFO 1/2, FLT ENV, MOD ENV, VEL, MW, or the M1-M8 macro chips in the header) onto any knob.
  **Alt+drag** a knob to change depth, **right-click** to list or remove its modulation.
- **FX:** Distortion, EQ, Chorus, Phaser, Delay (tempo-synced, ping-pong), Reverb, Compressor,
  and the Arpeggiator (Up / Down / Up-Down / Random / As Played, 1-4 octaves, gate).
- **Mod Matrix:** all 16 slots with source, target and bipolar amount.

**Presets:** use the bar in the header (`<` `>`, click the name for the list, **Save** for your
own). User presets are stored in `%APPDATA%\Lumen\Presets`. The factory presets are also the
plug-in's host programs.

**Resynthesis:** set an oscillator's Mode to **Resynth** and drop a WAV / AIFF / FLAC / Ogg file
on the big display (or click **Load sample...**). Lumen detects the pitch (the root note) and
analyses up to 255 harmonics over time; the keyboard then plays the sample as an instrument.
**Pos** = start point, **Speed** = how fast it moves through the sample (0 = frozen), **Playback**
= Once / Loop. All spectral tools work on samples too. The analysis is saved inside your project
and presets, so it still works if the file moves.

**Spectral tools** (per oscillator): additive harmonics / tilt / even level, Spectral Filter
(LP, HP, BP, Comb, Formant; tracks the note), Stretch (bell-like partials), Blur (slow, smeared
spectral motion), Harmonize (octave and fifth layers). Harmonic spectra are baked into a
band-limited wavetable with one inverse FFT (only when something changes), so unison stays cheap;
stretched spectra use a shared bank of 96 sine oscillators.

![Lumen main page](research/lumen-m5-main.png)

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

Off-screen UI screenshot: `LumenRenderTest.exe --screenshot out.png [page 0-3] ["Factory Preset Name"]`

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
