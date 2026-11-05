# Lumen (working title)

A hybrid wavetable + additive synthesizer plug-in (VST3, Windows first).
Every oscillator can switch between a **Wave** view and a **Spectral** (partials) view.

Status: **M0 skeleton**: a placeholder saw → lowpass → ADSR voice (16-voice poly), master gain,
dark-themed resizable UI with an on-screen keyboard. See `research/` for the full design.

## Build (Windows)

Requirements: Visual Studio 2022 (or Build Tools) with the C++ workload, CMake ≥ 3.22, Git.
JUCE is downloaded automatically on first configure.

```bash
cmake -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```

Outputs:
- `build/Lumen_artefacts/Release/VST3/Lumen.vst3`: copy to `C:\Program Files\Common Files\VST3\` to use in your DAW
- `build/Lumen_artefacts/Release/Standalone/Lumen.exe`: runs without a DAW

## Roadmap

| Milestone | Content |
|---|---|
| M0 ✅ | Project skeleton, parameters, state save/load, placeholder voice |
| M1 | Wavetable oscillators ×3, 2 filters, envelopes, LFOs |
| M2 | Drag-and-drop modulation, mod rings on knobs, hero display, theming |
| M3 | Additive oscillator, Wave ⇄ Spectral toggle, spectral strip |
| M4 | Audio resynthesis |
| M5 | FX rack, arpeggiator, Easy page, presets |
| M6 | Beta: pluginval, CPU tuning, installer |

## License

GPLv3, see [LICENSE](LICENSE). JUCE is used under its GPLv3 option.
A commercial edition may be offered later; see [CONTRIBUTING.md](CONTRIBUTING.md).

VST is a registered trademark of Steinberg Media Technologies GmbH.
