#include "Displays.h"
#include "Parameters.h"
#include "Theme.h"

namespace lumen
{
    // =========================================================================
    // HeroDisplay
    // =========================================================================
    namespace
    {
        juce::Path framePath (const Wavetable& wt, float position, juce::Rectangle<float> area, int points = 256)
        {
            const float framePos = juce::jlimit (0.0f, 1.0f, position) * (float) (wt.getNumFrames() - 1);
            const int f0 = (int) framePos;
            const int f1 = juce::jmin (f0 + 1, wt.getNumFrames() - 1);
            const float frac = framePos - (float) f0;
            const float* a = wt.getFrame (0, f0);
            const float* b = wt.getFrame (0, f1);

            juce::Path path;
            for (int i = 0; i < points; ++i)
            {
                const int idx = i * Wavetable::tableSize / points;
                const float v = a[idx] + (b[idx] - a[idx]) * frac;
                const float x = area.getX() + area.getWidth() * (float) i / (float) (points - 1);
                const float y = area.getCentreY() - v * area.getHeight() * 0.45f;
                if (i == 0) path.startNewSubPath (x, y);
                else        path.lineTo (x, y);
            }
            return path;
        }
    }

    HeroDisplay::HeroDisplay (juce::AudioProcessorValueTreeState& s, const WavetableBank& b, const ModDisplay& d)
        : state (s), bank (b), display (d)
    {
        setTitle ("Wavetable display");
    }

    void HeroDisplay::setOsc (int index)
    {
        osc = juce::jlimit (0, param::numOscs - 1, index);
        on = -1;   // force refresh
        refresh();
    }

    float HeroDisplay::liveValue (const char* name, int field) const
    {
        auto* prm = state.getParameter (param::osc (osc, name));
        float norm = prm->getValue();
        if (field >= 0)
            norm = juce::jlimit (0.0f, 1.0f, norm + display.offset (param::tgt::osc (osc, (param::tgt::OscField) field)));
        return prm->convertFrom0to1 (norm);
    }

    spectral::Params HeroDisplay::currentSpectralParams() const
    {
        using namespace param::tgt;
        auto raw = [this] (const char* n) { return state.getRawParameterValue (param::osc (osc, n))->load(); };

        spectral::Params sp;
        sp.mode         = (spectral::Mode) (int) raw ("mode");
        sp.table        = (int) raw ("table");
        sp.position     = liveValue ("pos", OscPos);
        sp.harmonics    = raw ("harmonics");
        sp.tilt         = liveValue ("tilt", OscTilt);
        sp.even         = raw ("even");
        sp.stretch      = liveValue ("stretch", OscStretch);
        sp.blur         = liveValue ("blur", OscBlur);
        sp.filter       = (spectral::FilterType) (int) raw ("specFilter");
        sp.cutoff       = liveValue ("specCut", OscSpecCutoff);
        sp.resonance    = liveValue ("specRes", OscSpecRes);
        sp.harmonize    = (spectral::Harmonize) (int) raw ("harmonize");
        sp.harmonizeMix = liveValue ("harmMix", OscHarmMix);
        return sp;
    }

    void HeroDisplay::refresh()
    {
        const float o = state.getRawParameterValue (param::osc (osc, "on"))->load();
        const float t = state.getRawParameterValue (param::osc (osc, "table"))->load();
        const float p = state.getRawParameterValue (param::osc (osc, "pos"))->load();
        const float live = juce::jlimit (0.0f, 1.0f, p + display.offset (param::tgt::osc (osc, param::tgt::OscPos)));

        const auto sp = currentSpectralParams();
        const bool resView = sp.mode == spectral::Mode::Resynth;
        const bool specView = ! resView && (sp.mode == spectral::Mode::Additive
                                            || state.getRawParameterValue (param::osc (osc, "spectral"))->load() > 0.5f);

        auto data = getResynth != nullptr ? getResynth (osc) : nullptr;
        const float head = display.owner.load() >= 0 ? display.resynthPos[(size_t) osc].load() : live;

        if (o != on || t != table || p != basePos || std::abs (live - livePos) > 0.001f
            || specView != spectralView || resView != resynthView || ! (sp == lastSpectral)
            || data != resynthData || std::abs (head - playhead) > 0.001f)
        {
            on = o; table = t; basePos = p; livePos = live;
            spectralView = specView;
            resynthView = resView;
            lastSpectral = sp;
            resynthData = std::move (data);
            playhead = head;
            repaint();
        }
    }

    juce::Rectangle<float> HeroDisplay::tabBounds (int i) const
    {
        const float w = 30.0f, h = 22.0f;
        return { (float) getWidth() - 12.0f - (float) (param::numOscs - i) * (w + 4.0f), 10.0f, w, h };
    }

    juce::Rectangle<float> HeroDisplay::loadButtonBounds() const
    {
        if (compact)
            return { (float) getWidth() - 62.0f, 4.0f, 56.0f, 16.0f };
        return { tabBounds (0).getX() - 128.0f, 10.0f, 118.0f, 22.0f };
    }

    juce::Rectangle<float> HeroDisplay::innerBounds() const
    {
        const auto bounds = getLocalBounds().toFloat();
        return compact ? bounds.reduced (10.0f, 6.0f).withTrimmedTop (18.0f)
                       : bounds.reduced (20.0f, 16.0f).withTrimmedTop (30.0f);
    }

    void HeroDisplay::mouseDown (const juce::MouseEvent& e)
    {
        draggingPos = false;
        if (! compact || (resynthView && loadButtonBounds().contains (e.position)))
            return;
        if (lastSpectral.mode == spectral::Mode::Additive || (resynthView && resynthData == nullptr))
            return;

        auto* prm = state.getParameter (param::osc (osc, "pos"));
        draggingPos = true;
        dragStartNorm = prm->getValue();
        prm->beginChangeGesture();
        mouseDrag (e);
    }

    void HeroDisplay::mouseDrag (const juce::MouseEvent& e)
    {
        if (! draggingPos)
            return;
        auto* prm = state.getParameter (param::osc (osc, "pos"));
        const auto inner = innerBounds();
        // Samples: click where to start. Wavetables: drag up / down through the frames.
        const float norm = resynthView ? (e.position.x - inner.getX()) / inner.getWidth()
                                       : dragStartNorm - (float) e.getDistanceFromDragStartY() / 150.0f;
        prm->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, norm));
    }

    bool HeroDisplay::isInterestedInFileDrag (const juce::StringArray& files)
    {
        for (const auto& f : files)
            if (juce::File (f).hasFileExtension ("wav;aif;aiff;flac;ogg"))
                return true;
        return false;
    }

    void HeroDisplay::filesDropped (const juce::StringArray& files, int, int)
    {
        dropHover = false;
        repaint();
        for (const auto& f : files)
            if (juce::File (f).hasFileExtension ("wav;aif;aiff;flac;ogg"))
            {
                if (onLoadFile) onLoadFile (osc, juce::File (f));
                return;
            }
    }

    void HeroDisplay::chooseFile()
    {
        chooser = std::make_unique<juce::FileChooser> ("Load a sample to resynthesise",
                                                       juce::File::getSpecialLocation (juce::File::userMusicDirectory),
                                                       "*.wav;*.aif;*.aiff;*.flac;*.ogg");
        juce::Component::SafePointer<HeroDisplay> safe (this);
        const int target = osc;
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [safe, target] (const juce::FileChooser& fc)
                              {
                                  if (safe != nullptr && fc.getResult().existsAsFile() && safe->onLoadFile)
                                      safe->onLoadFile (target, fc.getResult());
                              });
    }

    void HeroDisplay::mouseUp (const juce::MouseEvent& e)
    {
        if (draggingPos)
        {
            draggingPos = false;
            state.getParameter (param::osc (osc, "pos"))->endChangeGesture();
            return;
        }

        if ((resynthView || ! compact) && loadButtonBounds().contains (e.position))
        {
            chooseFile();
            return;
        }
        if (compact)
            return;

        for (int i = 0; i < param::numOscs; ++i)
            if (tabBounds (i).contains (e.position))
            {
                setOsc (i);
                if (onOscSelected) onOscSelected (i);
            }
    }

    void HeroDisplay::paint (juce::Graphics& g)
    {
        auto bounds = getLocalBounds().toFloat();
        const auto colour = theme::forOsc (osc);
        const bool active = on > 0.5f;
        const auto base = active ? colour : theme::textDim;
        const auto& wt = bank.get ((int) table);

        // Background with a subtle glow in the oscillator colour
        const float radius = compact ? 6.0f : 8.0f;
        g.setColour (compact ? theme::well : theme::panel);
        g.fillRoundedRectangle (bounds.reduced (1.0f), radius);
        g.setGradientFill (juce::ColourGradient (base.withAlpha (0.10f), bounds.getCentreX(), bounds.getBottom(),
                                                 juce::Colours::transparentBlack, bounds.getCentreX(), bounds.getY(), false));
        g.fillRoundedRectangle (bounds.reduced (1.0f), radius);
        g.setColour (theme::panelEdge);
        g.drawRoundedRectangle (bounds.reduced (1.0f), radius, 1.0f);

        // Title
        if (! compact)
        {
            g.setColour (colour);
            g.setFont (juce::FontOptions (15.0f, juce::Font::bold));
            g.drawText ("OSC " + juce::String::charToString ((juce::juce_wchar) ('A' + osc)), bounds.reduced (14.0f, 10.0f).removeFromTop (22.0f),
                        juce::Justification::centredLeft);
        }
        g.setColour (theme::textDim);
        g.setFont (juce::FontOptions (compact ? 11.0f : 12.0f));
        juce::String info;
        if (resynthView)
        {
            if (resynthData == nullptr)
                info = compact ? "no sample loaded" : "RESYNTH  |  no sample: drop an audio file here or click Load";
            else
                info = resynthData->name + "  |  "
                     + (resynthData->pitched ? "root " + juce::MidiMessage::getMidiNoteName (resynthData->rootNote(), true, true, 4)
                                             : juce::String ("unpitched, root C2"))
                     + "  |  " + juce::String (resynthData->duration(), 1) + " s";
        }
        else if (spectralView && lastSpectral.mode == spectral::Mode::Additive)
            info = juce::String (compact ? "" : "SPECTRAL  |  ") + "Additive, " + juce::String (juce::roundToInt (lastSpectral.harmonics)) + " harmonics";
        else
            info = juce::String (spectralView && ! compact ? "SPECTRAL  |  " : "") + wt.getName() + "   frame "
                 + juce::String (juce::roundToInt (livePos * (float) (wt.getNumFrames() - 1)) + 1) + " / " + juce::String (wt.getNumFrames());
        if (! active)
            info += "   (off)";
        auto infoArea = compact ? bounds.reduced (10.0f, 4.0f).removeFromTop (16.0f)
                                : bounds.reduced (14.0f, 10.0f).removeFromTop (22.0f).withTrimmedLeft (64.0f);
        if (resynthView)   infoArea.setRight (loadButtonBounds().getX() - 6.0f);
        else if (! compact) infoArea.setRight (tabBounds (0).getX() - 10.0f);
        g.drawFittedText (info, infoArea.toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);

        // Tabs
        for (int i = 0; i < (compact ? 0 : param::numOscs); ++i)
        {
            const auto r = tabBounds (i);
            const auto c = theme::forOsc (i);
            g.setColour (i == osc ? c.withAlpha (0.25f) : theme::background);
            g.fillRoundedRectangle (r, 5.0f);
            g.setColour (i == osc ? c : theme::panelEdge);
            g.drawRoundedRectangle (r, 5.0f, 1.0f);
            g.setColour (i == osc ? c : theme::textDim);
            g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
            g.drawText (juce::String::charToString ((juce::juce_wchar) ('A' + i)), r, juce::Justification::centred);
        }

        // Load button (resynth mode)
        if (resynthView)
        {
            const auto r = loadButtonBounds();
            g.setColour (colour.withAlpha (0.18f));
            g.fillRoundedRectangle (r, 5.0f);
            g.setColour (colour);
            g.drawRoundedRectangle (r, 5.0f, 1.0f);
            g.setFont (juce::FontOptions (compact ? 10.5f : 12.0f, juce::Font::bold));
            g.drawText (compact ? "Load..." : "Load sample...", r, juce::Justification::centred);
        }

        auto inner = innerBounds();
        if (resynthView)
            paintResynth (g, inner, base, active);
        else if (spectralView)
            paintSpectrum (g, inner, base, active);
        else
            paintWave (g, inner, base, active);
    }

    void HeroDisplay::paintResynth (juce::Graphics& g, juce::Rectangle<float> inner, juce::Colour base, bool active)
    {
        if (dropHover)
        {
            g.setColour (base.withAlpha (0.15f));
            g.fillRoundedRectangle (inner, 6.0f);
            g.setColour (base);
            g.drawRoundedRectangle (inner, 6.0f, 2.0f);
        }

        if (resynthData == nullptr)
        {
            g.setColour (theme::textDim);
            g.setFont (juce::FontOptions (compact ? 12.0f : 16.0f));
            g.drawText (compact ? "Drop an audio file here" : "Drop a WAV, AIFF, FLAC or Ogg file here", inner, juce::Justification::centred);
            return;
        }

        // Spectrogram (time left to right, harmonics bottom to top on a log scale); cached.
        const auto& d = *resynthData;
        if (spectrogramFor != resynthData.get() || spectrogramColour != base || spectrogram.isNull())
        {
            // Each harmonic is drawn as a thin line at its exact log-frequency position.
            constexpr int rows = 320;
            spectrogram = juce::Image (juce::Image::ARGB, d.numFrames, rows, true);
            float maxA = 1.0e-9f;
            for (auto a : d.amps) maxA = juce::jmax (maxA, a);
            for (int f = 0; f < d.numFrames; ++f)
            {
                const float* fr = d.frame (f);
                for (int row = 0; row < rows; ++row)
                {
                    const double h = std::exp2 (8.0 * row / (rows - 1));                  // harmonic number at this row
                    const int k = juce::jlimit (1, ResynthData::numHarmonics, (int) std::round (h));
                    const double distOct = std::log2 (h / k);
                    const float line = (float) std::exp (-(distOct * distOct) / (2.0 * 0.03 * 0.03));
                    const float db = 20.0f * std::log10 (juce::jmax (1.0e-6f, fr[k] / maxA));
                    const float t = std::sqrt (juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f)) * line;
                    spectrogram.setPixelAt (f, rows - 1 - row, base.withAlpha (juce::jmin (1.0f, t * 1.2f)).brighter (t * 0.6f));
                }
            }
            spectrogramFor = resynthData.get();
            spectrogramColour = base;
        }

        auto area = inner.withTrimmedBottom (14.0f);
        g.setOpacity (active ? 1.0f : 0.5f);
        g.setImageResamplingQuality (juce::Graphics::mediumResamplingQuality);
        g.drawImage (spectrogram, area, juce::RectanglePlacement::stretchToFit);
        g.setOpacity (1.0f);

        // Time axis
        g.setColour (theme::textDim);
        g.setFont (juce::FontOptions (10.0f));
        for (int i = 0; i <= 4; ++i)
        {
            const float x = area.getX() + area.getWidth() * (float) i / 4.0f;
            g.drawText (juce::String (d.duration() * i / 4.0, 2) + " s", juce::Rectangle<float> (x - 30.0f, area.getBottom() + 1.0f, 60.0f, 12.0f),
                        juce::Justification::centred);
        }

        // Start position and live playhead
        const float startX = area.getX() + juce::jlimit (0.0f, 1.0f, basePos) * area.getWidth();
        g.setColour (theme::text.withAlpha (0.35f));
        g.drawVerticalLine ((int) startX, area.getY(), area.getBottom());
        const float headX = area.getX() + juce::jlimit (0.0f, 1.0f, playhead) * area.getWidth();
        g.setColour (theme::text);
        g.fillRect (juce::Rectangle<float> (headX - 1.0f, area.getY(), 2.0f, area.getHeight()));
    }

    void HeroDisplay::paintSpectrum (juce::Graphics& g, juce::Rectangle<float> inner, juce::Colour base, bool active)
    {
        spectral::Bins amps;
        const float gain = spectral::compute (lastSpectral, bank, amps);
        spectral::blurFrequency (amps, lastSpectral.blur);

        float maxA = 1.0e-9f;
        for (auto a : amps)
            maxA = juce::jmax (maxA, a * gain);

        // x: log frequency from half a harmonic to 256 harmonics; y: -60..0 dB
        auto area = inner.withTrimmedBottom (14.0f);
        auto xFor = [area] (double ratio) { return area.getX() + (float) ((std::log2 (ratio) + 1.0) / 9.0) * area.getWidth(); };
        auto yFor = [area] (float db) { return area.getBottom() - juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f) * area.getHeight(); };

        // Grid
        g.setFont (juce::FontOptions (10.0f));
        for (int h = 1; h <= 256; h *= 2)
        {
            const float x = xFor ((double) h);
            g.setColour (theme::panelEdge.withAlpha (0.6f));
            g.drawVerticalLine ((int) x, area.getY(), area.getBottom());
            g.setColour (theme::textDim);
            g.drawText (juce::String (h), juce::Rectangle<float> (x - 15.0f, area.getBottom() + 1.0f, 30.0f, 12.0f), juce::Justification::centred);
        }

        // Partials
        for (int j = 1; j < spectral::numBins; ++j)
        {
            const float a = amps[(size_t) j] * gain;
            if (a <= maxA * 0.001f)
                continue;
            const double ratio = spectral::binRatio (j, lastSpectral.stretch);
            if (ratio > 256.0)
                break;
            const float x = xFor (ratio);
            const float db = 20.0f * std::log10 (a / maxA);
            const float y = yFor (db);
            const float strength = juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f);
            g.setColour (base.withAlpha ((active ? 0.35f : 0.2f) + 0.65f * strength * (active ? 1.0f : 0.5f)));
            g.fillRect (juce::Rectangle<float> (x - 1.0f, y, 2.0f, area.getBottom() - y));
            g.fillEllipse (juce::Rectangle<float> (4.0f, 4.0f).withCentre ({ x, y }));
        }

        // Spectral filter curve
        if (lastSpectral.filter != spectral::FilterType::Off)
        {
            juce::Path curve;
            for (int i = 0; i <= 200; ++i)
            {
                const double ratio = std::exp2 (-1.0 + 9.0 * i / 200.0);
                const float fg = juce::jmax (1.0e-4f, spectral::filterGain (lastSpectral.filter, lastSpectral.cutoff, lastSpectral.resonance, (float) ratio));
                const float y = yFor (20.0f * std::log10 (fg));
                if (i == 0) curve.startNewSubPath (xFor (ratio), y);
                else        curve.lineTo (xFor (ratio), y);
            }
            g.setColour (theme::text.withAlpha (0.55f));
            g.strokePath (curve, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
    }

    void HeroDisplay::paintWave (juce::Graphics& g, juce::Rectangle<float> inner, juce::Colour base, bool active)
    {
        const auto& wt = bank.get ((int) table);

        // Depth stack
        auto areaForDepth = [inner] (float depth)
        {
            const float w = inner.getWidth() * 0.74f;
            const float h = inner.getHeight() * 0.62f;
            return juce::Rectangle<float> (inner.getX() + depth * (inner.getWidth() - w),
                                           inner.getBottom() - h - depth * (inner.getHeight() - h), w, h);
        };

        constexpr int stack = 16;
        for (int k = stack - 1; k >= 0; --k)
        {
            const float depth = (float) k / (float) (stack - 1);
            g.setColour (base.withAlpha (0.07f + 0.08f * (1.0f - depth)));
            g.strokePath (framePath (wt, depth, areaForDepth (depth), 160), juce::PathStrokeType (1.0f));
        }

        // Base position (faint) when modulation moves it
        if (std::abs (livePos - basePos) > 0.005f)
        {
            g.setColour (base.withAlpha (0.35f));
            g.strokePath (framePath (wt, basePos, areaForDepth (juce::jlimit (0.0f, 1.0f, basePos))),
                          juce::PathStrokeType (1.2f), juce::AffineTransform());
        }

        // Live frame
        const auto area = areaForDepth (livePos);
        auto path = framePath (wt, livePos, area);

        juce::Path fill (path);
        fill.lineTo (area.getRight(), area.getCentreY());
        fill.lineTo (area.getX(), area.getCentreY());
        fill.closeSubPath();
        g.setColour (base.withAlpha (0.14f));
        g.fillPath (fill);

        g.setColour (base.withAlpha (0.22f));
        g.strokePath (path, juce::PathStrokeType (6.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (base.withAlpha (active ? 1.0f : 0.5f));
        g.strokePath (path, juce::PathStrokeType (2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // =========================================================================
    // EnvDisplay
    // =========================================================================
    EnvDisplay::EnvDisplay (juce::AudioProcessorValueTreeState& s, int i, juce::Colour c) : colour (c)
    {
        const char* names[] = { "attack", "decay", "sustain", "release" };
        for (int k = 0; k < 4; ++k)
            params[(size_t) k] = s.getRawParameterValue (param::env (i, names[k]));
        setInterceptsMouseClicks (false, false);
    }

    void EnvDisplay::refresh()
    {
        bool changed = false;
        for (size_t k = 0; k < 4; ++k)
        {
            const float v = params[k]->load();
            changed |= v != last[k];
            last[k] = v;
        }
        if (changed)
            repaint();
    }

    void EnvDisplay::paint (juce::Graphics& g)
    {
        auto b = getLocalBounds().toFloat();
        g.setColour (theme::background);
        g.fillRoundedRectangle (b, 5.0f);
        b = b.reduced (6.0f, 5.0f);

        // Log-ish time scaling so 1 ms and 10 s both stay readable.
        auto w = [] (float seconds) { return std::log10 (1.0f + seconds * 200.0f); };
        const float a = w (last[0]), d = w (last[1]), s = last[2], r = w (last[3]);
        const float hold = 1.2f;
        const float scale = b.getWidth() / (a + d + hold + r);

        const float x0 = b.getX(), yTop = b.getY(), yBot = b.getBottom();
        const float xA = x0 + a * scale, xD = xA + d * scale, xS = xD + hold * scale, xR = xS + r * scale;
        const float yS = yBot - s * b.getHeight();

        juce::Path p;
        p.startNewSubPath (x0, yBot);
        p.lineTo (xA, yTop);
        p.quadraticTo (xA + (xD - xA) * 0.25f, yS, xD, yS);
        p.lineTo (xS, yS);
        p.quadraticTo (xS + (xR - xS) * 0.25f, yBot, xR, yBot);

        juce::Path fill (p);
        fill.closeSubPath();
        g.setGradientFill (juce::ColourGradient (colour.withAlpha (0.25f), 0, yTop, colour.withAlpha (0.02f), 0, yBot, false));
        g.fillPath (fill);
        g.setColour (colour);
        g.strokePath (p, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // =========================================================================
    // LfoDisplay
    // =========================================================================
    LfoDisplay::LfoDisplay (juce::AudioProcessorValueTreeState& s, const ModDisplay& d, int i, juce::Colour c)
        : shape (s.getRawParameterValue (param::lfo (i, "shape"))), display (d), index (i), colour (c)
    {
        setInterceptsMouseClicks (false, false);
    }

    float LfoDisplay::shapeValue (int s, float ph)
    {
        switch ((param::LfoShape) s)
        {
            case param::LfoShape::Sine:     return std::sin (ph * juce::MathConstants<float>::twoPi);
            case param::LfoShape::Triangle: return 1.0f - 4.0f * std::abs (ph - 0.5f);
            case param::LfoShape::Saw:      return 2.0f * ph - 1.0f;
            case param::LfoShape::Square:   return ph < 0.5f ? 1.0f : -1.0f;
            case param::LfoShape::SampleHold:
            {
                static const float steps[] = { 0.3f, -0.7f, 0.9f, -0.2f, 0.6f, -0.9f, 0.1f, -0.5f };
                return steps[juce::jlimit (0, 7, (int) (ph * 8.0f))];
            }
        }
        return 0.0f;
    }

    void LfoDisplay::refresh()
    {
        const float s = shape->load();
        const float ph = display.owner.load() >= 0 ? display.lfoPhase[(size_t) index].load() : -1.0f;
        if (s != lastShape || std::abs (ph - lastPhase) > 0.002f)
        {
            lastShape = s;
            lastPhase = ph;
            repaint();
        }
    }

    void LfoDisplay::paint (juce::Graphics& g)
    {
        auto b = getLocalBounds().toFloat();
        g.setColour (theme::background);
        g.fillRoundedRectangle (b, 5.0f);
        b = b.reduced (6.0f, 6.0f);

        g.setColour (theme::panelEdge);
        g.drawHorizontalLine ((int) b.getCentreY(), b.getX(), b.getRight());

        const int s = (int) lastShape;
        constexpr int points = 120;
        juce::Path p;
        for (int i = 0; i < points; ++i)
        {
            const float ph = (float) i / (float) (points - 1);
            const float x = b.getX() + ph * b.getWidth();
            const float y = b.getCentreY() - shapeValue (s, juce::jmin (ph, 0.9999f)) * b.getHeight() * 0.45f;
            if (i == 0) p.startNewSubPath (x, y);
            else        p.lineTo (x, y);
        }
        g.setColour (colour);
        g.strokePath (p, juce::PathStrokeType (1.6f));

        if (lastPhase >= 0.0f)
        {
            const float x = b.getX() + lastPhase * b.getWidth();
            const float y = b.getCentreY() - shapeValue (s, lastPhase) * b.getHeight() * 0.45f;
            g.setColour (colour.withAlpha (0.25f));
            g.drawVerticalLine ((int) x, b.getY(), b.getBottom());
            g.setColour (theme::text);
            g.fillEllipse (juce::Rectangle<float> (7.0f, 7.0f).withCentre ({ x, y }));
        }
    }
}
