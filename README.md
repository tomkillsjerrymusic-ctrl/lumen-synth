# Lumen (working title)

A hybrid wavetable + additive synthesizer plug-in (VST3, Windows first).
Every oscillator can switch between a **Wave** view and a **Spectral** (partials) view.

Status: **M2 modulation**: 3 wavetable oscillators (4 built-in morphing tables, up to 8-voice
unison), 2 filters (SVF 12 dB + ladder 24 dB, serial/parallel), 3 envelopes, 2 LFOs, 16-voice
polyphony, and a 16-slot mod matrix. See `research/` for the full design.

- **Drag-and-drop modulation:** drag a coloured source chip (LFO 1/2, FLT ENV, MOD ENV, VEL, MW)
  onto any knob. A ring in the source colour shows the depth; a dot shows the live value.
  **Alt+drag** a knob to change depth, **right-click** to list or remove its modulation.
- **Hero display:** large live wavetable view of the selected oscillator (click an oscillator
  panel or the A/B/C tabs), following the modulated position.
- **Mod Matrix tab:** all 16 slots with source, target and bipolar amount.

![Lumen M2](research/lumen-m2-screenshot.png)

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

Off-screen UI screenshot (demo modulation, a held note): `LumenRenderTest.exe --screenshot out.png [--matrix]`

Plug-in validation: download [pluginval](https://github.com/Tracktion/pluginval) into `tools/pluginval/`, then
`tools/pluginval/pluginval.exe --strictness-level 5 --validate build/Lumen_artefacts/Release/VST3/Lumen.vst3`

Outputs:
- `build/Lumen_artefacts/Release/VST3/Lumen.vst3`: copy to `C:\Program Files\Common Files\VST3\` to use in your DAW
- `build/Lumen_artefacts/Release/Standalone/Lumen.exe`: runs without a DAW

## Roadmap

| Milestone | Content |
|---|---|
| M0 ✅ | Project skeleton, parameters, state save/load, placeholder voice |
| M1 ✅ | Wavetable oscillators ×3, 2 filters, envelopes, LFOs |
| M2 ✅ | Drag-and-drop modulation, mod rings on knobs, hero display, mod matrix |
| M3 | Additive oscillator, Wave ⇄ Spectral toggle, spectral strip |
| M4 | Audio resynthesis |
| M5 | FX rack, arpeggiator, Easy page, presets |
| M6 | Beta: pluginval, CPU tuning, installer |

## License

GPLv3, see [LICENSE](LICENSE). JUCE is used under its GPLv3 option.
A commercial edition may be offered later; see [CONTRIBUTING.md](CONTRIBUTING.md).

VST is a registered trademark of Steinberg Media Technologies GmbH.
