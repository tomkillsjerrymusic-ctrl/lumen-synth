#include "Panels.h"
#include "dsp/Spectral.h"
#include <complex>

namespace lumen
{
    namespace
    {
        juce::String oscLetter (int i) { return juce::String::charToString ((juce::juce_wchar) ('A' + i)); }

        // Lays out equal-width cells from left to right.
        template <typename... Cells>
        void layoutRow (juce::Rectangle<int> row, Cells&... cells)
        {
            const int w = row.getWidth() / (int) sizeof... (cells);
            (cells.setBounds (row.removeFromLeft (w)), ...);
        }

        void drawHint (juce::Graphics& g, juce::Rectangle<int> area, const juce::String& text)
        {
            g.setColour (theme::textDim.withAlpha (0.8f));
            g.setFont (juce::FontOptions (11.0f));
            g.drawFittedText (text, area, juce::Justification::topLeft, 3, 0.9f);
        }
    }

    // =========================================================================
    // OscPanel
    // =========================================================================
    OscPanel::OscPanel (const UiContext& c, const WavetableBank& bank, int i)
        : state (c.state), index (i), colour (theme::forOsc (i)),
          power (c.state, param::osc (i, "on"), colour),
          mode (c.state, param::osc (i, "mode"), colour),
          table (c.state, param::osc (i, "table"), colour),
          playback (c.state, param::osc (i, "playback"), colour, "PLAY"),
          specFilter (c.state, param::osc (i, "specFilter"), colour, "FILTER"),
          harmonize (c.state, param::osc (i, "harmonize"), colour, "HARM"),
          spectral (c.state, param::osc (i, "spectral"), "SPECTRAL", colour),
          display (c.state, bank, c.display),
          oct (c.state, param::osc (i, "oct"), "OCT"),
          semi (c.state, param::osc (i, "semi"), "SEMI"),
          fine (c.state, param::osc (i, "fine"), "FINE"),
          unison (c.state, param::osc (i, "unison"), "UNI"),
          pos (c, param::osc (i, "pos"), "Position", colour),
          level (c, param::osc (i, "level"), "Level", colour),
          pan (c, param::osc (i, "pan"), "Pan", colour),
          detune (c, param::osc (i, "detune"), "Detune", colour),
          widthKnob (c, param::osc (i, "width"), "Width", colour),
          specCut (c, param::osc (i, "specCut"), "Cutoff", colour),
          specRes (c, param::osc (i, "specRes"), "Res", colour),
          harmMix (c, param::osc (i, "harmMix"), "Harm Mix", colour),
          stretch (c, param::osc (i, "stretch"), "Stretch", colour),
          blur (c, param::osc (i, "blur"), "Blur", colour),
          harmonics (c, param::osc (i, "harmonics"), "Partials", colour),
          tilt (c, param::osc (i, "tilt"), "Tilt", colour),
          even (c, param::osc (i, "even"), "Even", colour),
          speed (c, param::osc (i, "speed"), "Speed", colour)
    {
        display.setCompact (true);
        display.setOsc (index);

        mode.setTooltip ("Sound source: a wavetable, additive harmonics, or a resynthesised sample");
        table.setTooltip ("Wavetable (mouse wheel steps through them)");
        spectral.setTooltip ("Edit this wavetable as a spectrum: enables the spectral tools below");
        specFilter.setTooltip ("Spectral filter: shapes the harmonics directly and follows the note");
        harmonize.setTooltip ("Adds copies of the spectrum at musical intervals");
        playback.setTooltip ("Sample playback: play once or loop");
        display.setTooltip ("Drag up / down to move through the wavetable. Resynth: drop an audio file here, click to set the start.");

        for (auto* comp : std::initializer_list<juce::Component*> {
                 &power, &mode, &table, &playback, &specFilter, &harmonize, &spectral, &display,
                 &oct, &semi, &fine, &unison, &pos, &level, &pan, &detune, &widthKnob,
                 &specCut, &specRes, &harmMix, &stretch, &blur, &harmonics, &tilt, &even, &speed })
            addAndMakeVisible (*comp);

        setSize (width, height);
        refresh();
    }

    void OscPanel::refresh()
    {
        display.refresh();
        for (auto* k : { &pos, &level, &pan, &detune, &specCut, &specRes, &harmMix, &stretch, &blur, &tilt })
            k->refresh();

        // Grey out what has no effect in the current mode.
        const int m = (int) state.getRawParameterValue (param::osc (index, "mode"))->load();
        const int sp = state.getRawParameterValue (param::osc (index, "spectral"))->load() > 0.5f ? 1 : 0;
        if (m == lastMode && sp == lastSpectral)
            return;
        lastMode = m;
        lastSpectral = sp;

        const bool wavetable = m == (int) spectral::Mode::Wavetable;
        const bool additive  = m == (int) spectral::Mode::Additive;
        const bool resynth   = m == (int) spectral::Mode::Resynth;
        const bool spectralOn = ! wavetable || sp == 1;

        table.setActive (wavetable);
        spectral.setActive (wavetable);
        pos.setActive (! additive);
        playback.setActive (resynth);
        speed.setActive (resynth);
        for (auto* k : { &harmonics, &tilt, &even })
            k->setActive (additive);
        for (auto* k : { &specCut, &specRes, &harmMix, &stretch, &blur })
            k->setActive (spectralOn);
        specFilter.setActive (spectralOn);
        harmonize.setActive (spectralOn);
    }

    void OscPanel::paint (juce::Graphics& g)
    {
        paintPanel (g, getLocalBounds(), colour, "OSC " + oscLetter (index), 32);

        g.setColour (theme::panelEdge);
        g.drawHorizontalLine (286, 8.0f, (float) getWidth() - 8.0f);
    }

    void OscPanel::resized()
    {
        const int w = getWidth(), pad = 8, inner = w - 2 * pad;

        power.setBounds (pad, 4, 18, 18);
        mode.setBounds (w - pad - 92, 3, 92, 20);
        spectral.setBounds (w - pad - 92 - 4 - 70, 3, 70, 20);

        display.setBounds (pad, 28, inner, 130);

        table.setBounds (pad, 164, 158, 22);
        playback.setBounds (pad + 162, 164, inner - 162, 22);

        const int nw = (inner - 3 * 4) / 4;
        int x = pad;
        for (auto* n : { &oct, &semi, &fine, &unison })
        {
            n->setBounds (x, 192, nw, 22);
            x += nw + 4;
        }

        layoutRow ({ pad, 220, inner, 62 }, pos, level, pan, detune, widthKnob);

        specFilter.setBounds (pad, 292, 122, 22);
        harmonize.setBounds (pad + 126, 292, inner - 126, 22);

        layoutRow ({ pad, 320, inner, 62 }, specCut, specRes, harmMix, stretch, blur);
        layoutRow ({ pad, 384, inner * 4 / 5, 62 }, harmonics, tilt, even, speed);
    }

    // =========================================================================
    // FilterDisplay
    // =========================================================================
    namespace
    {
        constexpr float minHz = 20.0f, maxHz = 20000.0f, minDb = -30.0f, maxDb = 18.0f;

        float xForHz (juce::Rectangle<float> a, float hz)
        {
            return a.getX() + std::log (hz / minHz) / std::log (maxHz / minHz) * a.getWidth();
        }
        float hzForX (juce::Rectangle<float> a, float x)
        {
            return minHz * std::pow (maxHz / minHz, juce::jlimit (0.0f, 1.0f, (x - a.getX()) / a.getWidth()));
        }
    }

    FilterDisplay::FilterDisplay (const UiContext& c, int i)
        : display (c.display), index (i),
          cutoff (c.state.getParameter (param::filter (i, "cutoff"))),
          res (c.state.getParameter (param::filter (i, "res"))),
          type (c.state.getRawParameterValue (param::filter (i, "type"))),
          on (c.state.getRawParameterValue (param::filter (i, "on")))
    {
        setTooltip ("Drag left / right for cutoff, up / down for resonance");
        setMouseCursor (juce::MouseCursor::CrosshairCursor);
    }

    // Idealised response of each filter type; ratio = frequency / cutoff.
    float FilterDisplay::magnitude (int t, float w, float resonance)
    {
        const auto ft = (param::FilterType) t;
        if (ft == param::FilterType::LP24 || ft == param::FilterType::HP24)
        {
            const std::complex<float> jw (0.0f, w);
            const auto stage = ft == param::FilterType::LP24 ? 1.0f / (1.0f + jw) : jw / (1.0f + jw);
            const auto g4 = stage * stage * stage * stage;
            const float k = resonance * 0.95f * 3.9f;
            return std::abs (g4 / (1.0f + k * g4)) * (1.0f + k * 0.5f);
        }

        const float q = 0.707f * std::pow (14.14f, resonance);
        const float den = std::sqrt ((1.0f - w * w) * (1.0f - w * w) + (w / q) * (w / q));
        switch (ft)
        {
            case param::FilterType::LP12: return 1.0f / den;
            case param::FilterType::HP12: return w * w / den;
            default:                      return (w / q) / den * juce::jmax (1.0f, q * 0.5f);
        }
    }

    juce::Path FilterDisplay::curve (juce::Rectangle<float> a, float cutoffHz) const
    {
        juce::Path p;
        constexpr int points = 140;
        for (int i = 0; i < points; ++i)
        {
            const float hz = minHz * std::pow (maxHz / minHz, (float) i / (float) (points - 1));
            const float db = juce::Decibels::gainToDecibels (magnitude ((int) lastType, hz / cutoffHz, lastRes), -80.0f);
            const float y = a.getBottom() - juce::jlimit (-0.05f, 1.0f, (db - minDb) / (maxDb - minDb)) * a.getHeight();
            if (i == 0) p.startNewSubPath (a.getX(), y);
            else        p.lineTo (xForHz (a, hz), y);
        }
        return p;
    }

    void FilterDisplay::refresh()
    {
        const float c = cutoff->getValue();
        const float live = juce::jlimit (0.0f, 1.0f, c + display.offset (param::tgt::flt (index, param::tgt::FltCutoff)));
        const float r = juce::jlimit (0.0f, 1.0f, res->getValue() + display.offset (param::tgt::flt (index, param::tgt::FltRes)));
        const float t = type->load(), o = on->load();

        if (c != lastCutoff || std::abs (live - lastLive) > 0.001f || std::abs (r - lastRes) > 0.001f || t != lastType || o != lastOn)
        {
            lastCutoff = c; lastLive = live; lastRes = r; lastType = t; lastOn = o;
            repaint();
        }
    }

    void FilterDisplay::paint (juce::Graphics& g)
    {
        const auto b = getLocalBounds().toFloat();
        g.setColour (theme::well);
        g.fillRoundedRectangle (b, 6.0f);

        const auto a = b.reduced (6.0f, 5.0f);
        const bool active = lastOn > 0.5f;
        const auto colour = active ? theme::filter : theme::textDim;

        // Grid: decades and the 0 dB line
        g.setColour (theme::panelEdge.withAlpha (0.55f));
        for (float hz : { 100.0f, 1000.0f, 10000.0f })
            g.drawVerticalLine ((int) xForHz (a, hz), a.getY(), a.getBottom());
        const float zeroY = a.getBottom() - (0.0f - minDb) / (maxDb - minDb) * a.getHeight();
        g.drawHorizontalLine ((int) zeroY, a.getX(), a.getRight());
        g.setColour (theme::textDim.withAlpha (0.6f));
        g.setFont (juce::FontOptions (9.0f));
        g.drawText ("100", juce::Rectangle<float> (xForHz (a, 100.0f) + 2.0f, a.getBottom() - 10.0f, 30.0f, 10.0f), juce::Justification::left);
        g.drawText ("1k",  juce::Rectangle<float> (xForHz (a, 1000.0f) + 2.0f, a.getBottom() - 10.0f, 30.0f, 10.0f), juce::Justification::left);
        g.drawText ("10k", juce::Rectangle<float> (xForHz (a, 10000.0f) + 2.0f, a.getBottom() - 10.0f, 30.0f, 10.0f), juce::Justification::left);

        juce::Graphics::ScopedSaveState clip (g);
        g.reduceClipRegion (b.toNearestInt());

        const float baseHz = cutoff->convertFrom0to1 (lastCutoff);
        const float liveHz = cutoff->convertFrom0to1 (lastLive);

        // Unmodulated curve (faint) when modulation moves the cutoff
        if (std::abs (lastLive - lastCutoff) > 0.002f)
        {
            g.setColour (colour.withAlpha (0.3f));
            g.strokePath (curve (a, baseHz), juce::PathStrokeType (1.2f));
        }

        auto path = curve (a, liveHz);
        juce::Path fill (path);
        fill.lineTo (a.getRight(), b.getBottom());
        fill.lineTo (a.getX(), b.getBottom());
        fill.closeSubPath();
        g.setGradientFill (juce::ColourGradient (colour.withAlpha (active ? 0.28f : 0.12f), 0.0f, a.getY(),
                                                 colour.withAlpha (0.02f), 0.0f, a.getBottom(), false));
        g.fillPath (fill);
        g.setColour (colour.withAlpha (active ? 1.0f : 0.5f));
        g.strokePath (path, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // Cutoff handle
        const float hx = xForHz (a, juce::jlimit (minHz, maxHz, baseHz));
        g.setColour (theme::text.withAlpha (isMouseOverOrDragging() ? 0.9f : 0.45f));
        g.drawVerticalLine ((int) hx, a.getY(), a.getBottom());
    }

    void FilterDisplay::mouseDown (const juce::MouseEvent& e)
    {
        cutoff->beginChangeGesture();
        res->beginChangeGesture();
        mouseDrag (e);
    }

    void FilterDisplay::mouseDrag (const juce::MouseEvent& e)
    {
        const auto a = getLocalBounds().toFloat().reduced (6.0f, 5.0f);
        cutoff->setValueNotifyingHost (cutoff->convertTo0to1 (hzForX (a, e.position.x)));
        res->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, 1.0f - (e.position.y - a.getY()) / a.getHeight()));
    }

    void FilterDisplay::mouseUp (const juce::MouseEvent&)
    {
        cutoff->endChangeGesture();
        res->endChangeGesture();
        repaint();
    }

    // =========================================================================
    // FilterPanel / RoutingPanel
    // =========================================================================
    FilterPanel::FilterPanel (const UiContext& c, int i)
        : index (i),
          power (c.state, param::filter (i, "on"), theme::filter),
          type (c.state, param::filter (i, "type"), theme::filter),
          display (c, i),
          cutoff (c, param::filter (i, "cutoff"), "Cutoff", theme::filter),
          res (c, param::filter (i, "res"), "Res", theme::filter),
          drive (c, param::filter (i, "drive"), "Drive", theme::filter),
          env (c, param::filter (i, "env"), "Env", theme::filter),
          key (c, param::filter (i, "key"), "Key", theme::filter)
    {
        for (auto* comp : std::initializer_list<juce::Component*> { &power, &type, &display, &cutoff, &res, &drive, &env, &key })
            addAndMakeVisible (*comp);
        env.knob.setTooltip ("How far the Filter Env moves the cutoff (up to 5 octaves either way)");
        key.knob.setTooltip ("Key tracking: the cutoff follows the note you play");
        setSize (width, height);
    }

    void FilterPanel::refresh()
    {
        display.refresh();
        cutoff.refresh();
        res.refresh();
        drive.refresh();
        env.refresh();
    }

    void FilterPanel::paint (juce::Graphics& g)
    {
        paintPanel (g, getLocalBounds(), theme::filter, "FILTER " + juce::String (index + 1), 32);
    }

    void FilterPanel::resized()
    {
        const int pad = 8, inner = getWidth() - 2 * pad;
        power.setBounds (pad, 4, 18, 18);
        type.setBounds (getWidth() - pad - 92, 3, 92, 20);
        display.setBounds (pad, 28, inner, 86);
        layoutRow ({ pad, 120, inner, 66 }, cutoff, res, drive, env, key);
    }

    RoutingPanel::RoutingPanel (const UiContext& c)
        : routing (c.state, param::filterRouting, theme::filter)
    {
        routing.setTooltip ("Serial: Filter 1 feeds Filter 2.  Parallel: both filter the oscillators side by side.");
        addAndMakeVisible (routing);
    }

    void RoutingPanel::paint (juce::Graphics& g)
    {
        paintPanel (g, getLocalBounds(), theme::filter, {});
        g.setColour (theme::filter);
        g.setFont (juce::FontOptions (12.5f, juce::Font::bold));
        g.drawText ("ROUTING", getLocalBounds().withTrimmedLeft (10), juce::Justification::centredLeft);
    }

    void RoutingPanel::resized()
    {
        routing.setBounds (getLocalBounds().withTrimmedLeft (96).reduced (8, 13));
    }

    // =========================================================================
    // EnvEditor
    // =========================================================================
    EnvEditor::EnvEditor (juce::AudioProcessorValueTreeState& s, int i, juce::Colour c) : colour (c)
    {
        const char* names[] = { "attack", "decay", "sustain", "release" };
        for (size_t k = 0; k < 4; ++k)
            p[k] = s.getParameter (param::env (i, names[k]));
    }

    EnvEditor::Geometry EnvEditor::geometry() const
    {
        const auto b = getLocalBounds().toFloat().reduced (14.0f, 12.0f).withTrimmedBottom (16.0f);
        Geometry g {};
        const float hold = b.getWidth() * 0.14f;
        g.segment = (b.getWidth() - hold) / 3.0f;
        g.x0 = b.getX();
        g.xA = g.x0 + p[0]->getValue() * g.segment;
        g.xD = g.xA + p[1]->getValue() * g.segment;
        g.xS = g.xD + hold;
        g.xR = g.xS + p[3]->getValue() * g.segment;
        g.yTop = b.getY();
        g.yBot = b.getBottom();
        g.yS = g.yBot - p[2]->getValue() * b.getHeight();
        return g;
    }

    juce::Point<float> EnvEditor::nodePosition (int node) const
    {
        const auto g = geometry();
        switch (node)
        {
            case attackNode:  return { g.xA, g.yTop };
            case decayNode:   return { g.xD, g.yS };
            case releaseNode: return { g.xR, g.yBot };
            default:          return {};
        }
    }

    int EnvEditor::nodeAt (juce::Point<float> pos) const
    {
        int best = none;
        float bestDist = 18.0f;
        for (int n = attackNode; n <= releaseNode; ++n)
        {
            const float d = nodePosition (n).getDistanceFrom (pos);
            if (d < bestDist) { bestDist = d; best = n; }
        }
        return best;
    }

    void EnvEditor::refresh()
    {
        bool changed = false;
        for (size_t k = 0; k < 4; ++k)
        {
            const float v = p[k]->getValue();
            changed |= v != last[k];
            last[k] = v;
        }
        if (changed)
            repaint();
    }

    void EnvEditor::paint (juce::Graphics& g)
    {
        const auto b = getLocalBounds().toFloat();
        g.setColour (theme::well);
        g.fillRoundedRectangle (b, 6.0f);

        const auto geo = geometry();

        // Level grid
        g.setColour (theme::panelEdge.withAlpha (0.5f));
        for (float f : { 0.0f, 0.5f, 1.0f })
            g.drawHorizontalLine ((int) (geo.yBot - f * (geo.yBot - geo.yTop)), b.getX() + 8.0f, b.getRight() - 8.0f);

        juce::Path path;
        path.startNewSubPath (geo.x0, geo.yBot);
        path.lineTo (geo.xA, geo.yTop);
        path.quadraticTo (geo.xA + (geo.xD - geo.xA) * 0.25f, geo.yS, geo.xD, geo.yS);
        path.lineTo (geo.xS, geo.yS);
        path.quadraticTo (geo.xS + (geo.xR - geo.xS) * 0.25f, geo.yBot, geo.xR, geo.yBot);

        juce::Path fill (path);
        fill.closeSubPath();
        g.setGradientFill (juce::ColourGradient (colour.withAlpha (0.30f), 0.0f, geo.yTop, colour.withAlpha (0.03f), 0.0f, geo.yBot, false));
        g.fillPath (fill);

        // The held (sustain) part is drawn dashed: it lasts as long as the key.
        g.setColour (colour);
        g.strokePath (path, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (theme::well.withAlpha (0.75f));
        for (float x = geo.xD + 6.0f; x < geo.xS - 4.0f; x += 9.0f)
            g.fillRect (juce::Rectangle<float> (x, geo.yS - 2.0f, 4.0f, 4.0f));

        for (int n = attackNode; n <= releaseNode; ++n)
        {
            const auto pt = nodePosition (n);
            const bool hot = n == hover || n == dragging;
            g.setColour (theme::well);
            g.fillEllipse (juce::Rectangle<float> (12.0f, 12.0f).withCentre (pt));
            g.setColour (hot ? theme::text : colour);
            g.drawEllipse (juce::Rectangle<float> (hot ? 11.0f : 9.0f, hot ? 11.0f : 9.0f).withCentre (pt), 2.0f);
        }

        // Read-outs
        const char* captions[] = { "ATTACK", "DECAY", "SUSTAIN", "RELEASE" };
        const int nodeFor[] = { attackNode, decayNode, decayNode, releaseNode };
        auto row = b.reduced (14.0f, 0.0f).removeFromBottom (18.0f);
        const float cellW = row.getWidth() / 4.0f;
        g.setFont (juce::FontOptions (10.5f));
        for (int k = 0; k < 4; ++k)
        {
            const bool hot = nodeFor[k] == hover || nodeFor[k] == dragging;
            g.setColour (hot ? theme::text : theme::textDim);
            g.drawText (juce::String (captions[k]) + "  " + formatParamValue (*p[(size_t) k]),
                        row.removeFromLeft (cellW), juce::Justification::centredLeft);
        }
    }

    void EnvEditor::mouseMove (const juce::MouseEvent& e)
    {
        const int n = nodeAt (e.position);
        if (n != hover)
        {
            hover = n;
            setMouseCursor (n == none ? juce::MouseCursor::NormalCursor : juce::MouseCursor::DraggingHandCursor);
            repaint();
        }
    }

    void EnvEditor::mouseExit (const juce::MouseEvent&)
    {
        if (hover != none && dragging == none)
        {
            hover = none;
            repaint();
        }
    }

    void EnvEditor::mouseDown (const juce::MouseEvent& e)
    {
        dragging = nodeAt (e.position);
        if (dragging == attackNode)  p[0]->beginChangeGesture();
        if (dragging == decayNode)   { p[1]->beginChangeGesture(); p[2]->beginChangeGesture(); }
        if (dragging == releaseNode) p[3]->beginChangeGesture();
        repaint();
    }

    void EnvEditor::mouseDrag (const juce::MouseEvent& e)
    {
        if (dragging == none)
            return;
        const auto geo = geometry();
        auto norm = [&geo] (float x, float from) { return juce::jlimit (0.0f, 1.0f, (x - from) / geo.segment); };

        if (dragging == attackNode)
            p[0]->setValueNotifyingHost (norm (e.position.x, geo.x0));
        else if (dragging == decayNode)
        {
            p[1]->setValueNotifyingHost (norm (e.position.x, geo.xA));
            p[2]->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, (geo.yBot - e.position.y) / (geo.yBot - geo.yTop)));
        }
        else if (dragging == releaseNode)
            p[3]->setValueNotifyingHost (norm (e.position.x, geo.xS));
        refresh();
    }

    void EnvEditor::mouseUp (const juce::MouseEvent&)
    {
        if (dragging == attackNode)  p[0]->endChangeGesture();
        if (dragging == decayNode)   { p[1]->endChangeGesture(); p[2]->endChangeGesture(); }
        if (dragging == releaseNode) p[3]->endChangeGesture();
        dragging = none;
        repaint();
    }

    // =========================================================================
    // ModPanel
    // =========================================================================
    struct ModPanel::Tab final : juce::Component
    {
        Tab (ModPanel& o, int i, juce::String t, juce::Colour c, int source, std::unique_ptr<juce::Component> thumbnail)
            : owner (o), index (i), title (std::move (t)), colour (c), thumb (std::move (thumbnail))
        {
            if (source >= 0)
            {
                chip = std::make_unique<DragChip> (source, title);
                chip->onClick = [this] { owner.select (index); };
                addAndMakeVisible (*chip);
            }
            addAndMakeVisible (*thumb);
        }

        void paint (juce::Graphics& g) override
        {
            const bool on = owner.getSelected() == index;
            auto r = getLocalBounds().toFloat().reduced (0.5f);
            g.setColour (on ? theme::panel : theme::panel.darker (0.35f));
            g.fillRoundedRectangle (r, 6.0f);
            g.setColour (on ? colour.withAlpha (0.7f) : (isMouseOver (true) ? theme::panelEdge.brighter (0.4f) : theme::panelEdge));
            g.drawRoundedRectangle (r, 6.0f, 1.0f);

            if (chip == nullptr)
            {
                g.setColour (colour);
                g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
                g.drawText (title, getLocalBounds().withTrimmedLeft (12), juce::Justification::centredLeft);
            }
        }

        void resized() override
        {
            if (chip != nullptr)
                chip->setBounds (6, (getHeight() - 17) / 2, chip->getPreferredWidth(), 17);
            thumb->setBounds (getWidth() - 62, 5, 56, getHeight() - 10);
        }

        void mouseDown (const juce::MouseEvent&) override { owner.select (index); }
        void mouseEnter (const juce::MouseEvent&) override { repaint(); }
        void mouseExit (const juce::MouseEvent&) override  { repaint(); }

        ModPanel& owner;
        const int index;
        juce::String title;
        juce::Colour colour;
        std::unique_ptr<DragChip> chip;
        std::unique_ptr<juce::Component> thumb;
    };

    struct ModPanel::EnvPage final : juce::Component
    {
        EnvPage (const UiContext& c, int i, juce::Colour col)
            : editor (c.state, i, col),
              attack (c, param::env (i, "attack"), "Attack", col),
              decay (c, param::env (i, "decay"), "Decay", col),
              sustain (c, param::env (i, "sustain"), "Sustain", col),
              release (c, param::env (i, "release"), "Release", col),
              hint (i == 0 ? "Amp Env shapes the volume of every note. Drag the points in the display or use the knobs."
                  : i == 1 ? "Filter Env moves the filter cutoff (Env knob on each filter). Drag its tab onto any knob to use it elsewhere."
                           : "Mod Env does nothing until you assign it: drag its tab onto any knob.")
        {
            for (auto* comp : std::initializer_list<juce::Component*> { &editor, &attack, &decay, &sustain, &release })
                addAndMakeVisible (*comp);
        }

        void paint (juce::Graphics& g) override { drawHint (g, { 544, 118, 272, 50 }, hint); }

        void resized() override
        {
            editor.setBounds (8, 8, 520, getHeight() - 16);
            layoutRow ({ 544, 22, 272, 84 }, attack, decay, sustain, release);
        }

        EnvEditor editor;
        KnobCell attack, decay, sustain, release;
        juce::String hint;
        EnvDisplay* thumb = nullptr;
    };

    struct ModPanel::LfoPage final : juce::Component
    {
        LfoPage (const UiContext& c, int i, juce::Colour col)
            : big (c.state, c.display, i, col),
              shape (c.state, param::lfo (i, "shape"), col),
              rate (c, param::lfo (i, "rate"), "Rate", col),
              sync (c.state, param::lfo (i, "sync"), "SYNC", col),
              division (c.state, param::lfo (i, "division"), col, "EVERY"),
              syncOn (c.state.getRawParameterValue (param::lfo (i, "sync")))
        {
            sync.setTooltip ("Lock this LFO to the host tempo");
            division.setTooltip ("Length of one LFO cycle when Sync is on");
            for (auto* comp : std::initializer_list<juce::Component*> { &big, &shape, &rate, &sync, &division })
                addAndMakeVisible (*comp);
        }

        void refresh()
        {
            big.refresh();
            rate.refresh();
            const int s = syncOn->load() > 0.5f ? 1 : 0;
            if (s != lastSync)
            {
                lastSync = s;
                rate.setActive (s == 0);
                division.setActive (s == 1);
            }
        }

        void paint (juce::Graphics& g) override
        {
            drawHint (g, { 632, 96, 184, 60 }, "Each note starts its own LFO. Drag the tab onto any knob to assign it.");
        }

        void resized() override
        {
            big.setBounds (8, 8, 520, getHeight() - 16);
            shape.setBounds (544, 14, 272, 24);
            rate.setBounds (544, 50, 72, 84);
            sync.setBounds (632, 62, 56, 22);
            division.setBounds (694, 62, 122, 22);
        }

        LfoDisplay big;
        ChoiceSwitch shape;
        KnobCell rate;
        TextToggle sync;
        ChoiceBox division;
        std::atomic<float>* syncOn;
        int lastSync = -1;
        LfoDisplay* thumb = nullptr;
    };

    ModPanel::ModPanel (const UiContext& c)
    {
        const char* envTitles[] = { "AMP ENV", "FILTER ENV", "MOD ENV" };
        const int envSources[]  = { -1, param::srcFilterEnv, param::srcModEnv };
        for (int i = 0; i < param::numEnvs; ++i)
        {
            const auto colour = envSources[i] >= 0 ? theme::forSource (envSources[i]) : theme::env;
            auto thumb = std::make_unique<EnvDisplay> (c.state, i, colour);
            auto page = std::make_unique<EnvPage> (c, i, colour);
            page->thumb = thumb.get();
            tabs.push_back (std::make_unique<Tab> (*this, (int) tabs.size(), envTitles[i], colour, envSources[i], std::move (thumb)));
            addChildComponent (*page);
            envPages.push_back (std::move (page));
        }
        for (int i = 0; i < param::numLfos; ++i)
        {
            const int src = param::srcLfo1 + i;
            const auto colour = theme::forSource (src);
            auto thumb = std::make_unique<LfoDisplay> (c.state, c.display, i, colour);
            auto page = std::make_unique<LfoPage> (c, i, colour);
            page->thumb = thumb.get();
            tabs.push_back (std::make_unique<Tab> (*this, (int) tabs.size(), "LFO " + juce::String (i + 1), colour, src, std::move (thumb)));
            addChildComponent (*page);
            lfoPages.push_back (std::move (page));
        }
        for (auto& t : tabs)
            addAndMakeVisible (*t);

        setSize (width, height);
        select (0);
    }

    ModPanel::~ModPanel() = default;

    void ModPanel::select (int tab)
    {
        tab = juce::jlimit (0, (int) tabs.size() - 1, tab);
        if (tab == selected)
            return;
        selected = tab;
        for (int i = 0; i < (int) envPages.size(); ++i)
            envPages[(size_t) i]->setVisible (i == tab);
        for (int i = 0; i < (int) lfoPages.size(); ++i)
            lfoPages[(size_t) i]->setVisible (i + (int) envPages.size() == tab);
        repaint();
    }

    void ModPanel::refresh()
    {
        for (auto& e : envPages)
        {
            e->thumb->refresh();
            if (e->isVisible())
                e->editor.refresh();
        }
        for (auto& l : lfoPages)
        {
            l->thumb->refresh();
            if (l->isVisible())
                l->refresh();
        }
    }

    void ModPanel::paint (juce::Graphics& g)
    {
        paintPanel (g, getLocalBounds().withTrimmedTop (38), theme::env, {});
    }

    void ModPanel::resized()
    {
        const int gap = 4, n = (int) tabs.size();
        const int w = (getWidth() - gap * (n - 1)) / n;
        for (int i = 0; i < n; ++i)
            tabs[(size_t) i]->setBounds (i * (w + gap), 0, i == n - 1 ? getWidth() - i * (w + gap) : w, 34);

        const auto body = getLocalBounds().withTrimmedTop (38);
        for (auto& e : envPages) e->setBounds (body);
        for (auto& l : lfoPages) l->setBounds (body);
    }

    // =========================================================================
    // VoicePanel
    // =========================================================================
    VoicePanel::VoicePanel (const UiContext& c)
        : mode (c.state, param::voiceMode, theme::global),
          glide (c, param::glide, "Glide", theme::global),
          pitch (c, param::pitch, "Pitch", theme::global),
          bend (c.state, param::bendRange, "BEND"),
          velocity (param::srcVelocity, "VEL"),
          modWheel (param::srcModWheel, "MW"),
          arpOn (c.state, param::arp ("on"), theme::arp),
          arpMode (c.state, param::arp ("mode"), theme::arp),
          arpRate (c.state, param::arp ("rate"), theme::arp),
          arpOctaves (c.state, param::arp ("octaves"), "OCT")
    {
        mode.setTooltip ("Poly: chords.  Mono: one note, every key restarts the envelopes.  "
                         "Legato: one note, overlapping keys slide without restarting.");
        glide.knob.setTooltip ("Glide: time to slide from the previous note to the new one");
        for (auto* comp : std::initializer_list<juce::Component*> { &mode, &glide, &pitch, &bend, &velocity, &modWheel,
                                                                    &arpOn, &arpMode, &arpRate, &arpOctaves })
            addAndMakeVisible (*comp);
    }

    void VoicePanel::refresh()
    {
        pitch.refresh();
    }

    void VoicePanel::paint (juce::Graphics& g)
    {
        paintPanel (g, getLocalBounds(), theme::global, "VOICE");

        g.setColour (theme::panelEdge);
        g.drawHorizontalLine (146, 8.0f, (float) getWidth() - 8.0f);
        g.setColour (theme::arp);
        g.setFont (juce::FontOptions (12.5f, juce::Font::bold));
        g.drawText ("ARP", juce::Rectangle<int> (30, 154, 34, 22), juce::Justification::centredLeft);

        drawHint (g, { 156, 62, 156, 20 }, "Pitch-bend range (semitones)");
        drawHint (g, { 10, 184, getWidth() - 20, 30 },
                  "Drag a coloured chip onto a knob to modulate it. Alt+drag the knob sets the depth, right-click removes it.");
    }

    void VoicePanel::resized()
    {
        const int w = getWidth();
        modWheel.setBounds (w - 8 - modWheel.getPreferredWidth(), 5, modWheel.getPreferredWidth(), 16);
        velocity.setBounds (modWheel.getX() - 4 - velocity.getPreferredWidth(), 5, velocity.getPreferredWidth(), 16);

        mode.setBounds (8, 30, w - 16, 24);
        glide.setBounds (8, 62, 66, 78);
        pitch.setBounds (78, 62, 66, 78);
        bend.setBounds (156, 86, 96, 22);

        arpOn.setBounds (8, 156, 18, 18);
        arpMode.setBounds (66, 154, 112, 22);
        arpRate.setBounds (182, 154, 68, 22);
        arpOctaves.setBounds (254, 154, w - 8 - 254, 22);
    }

    // =========================================================================
    // MacroRail
    // =========================================================================
    struct MacroRail::Macro
    {
        Macro (const UiContext& c, int i)
            : chip (param::srcMacro1 + i, "M" + juce::String (i + 1)),
              knob (-1, theme::forSource (param::srcMacro1), c.matrix, c.display),
              attachment (c.state, param::macro (i), knob)
        {
        }

        DragChip chip;
        ModKnob knob;
        juce::AudioProcessorValueTreeState::SliderAttachment attachment;
        juce::Label name;
        juce::String shownName;
    };

    MacroRail::MacroRail (const UiContext& c) : state (c.state)
    {
        for (int i = 0; i < param::numMacros; ++i)
        {
            auto m = std::make_unique<Macro> (c, i);
            m->knob.setTitle ("Macro " + juce::String (i + 1));
            m->knob.setTooltip ("Macro " + juce::String (i + 1) + ": drag its M" + juce::String (i + 1) + " handle onto any knob to control it.");

            m->name.setJustificationType (juce::Justification::centred);
            m->name.setFont (juce::FontOptions (11.0f));
            m->name.setMinimumHorizontalScale (0.7f);
            m->name.setColour (juce::Label::textColourId, theme::textDim);
            m->name.setEditable (false, true, false);
            m->name.setTooltip ("Double-click to rename");
            m->name.onTextChange = [this, i, label = &m->name]
            {
                state.state.setProperty (param::macroNameProperty (i), label->getText().trim(), nullptr);
            };

            addAndMakeVisible (m->knob);
            addAndMakeVisible (m->chip);
            addAndMakeVisible (m->name);
            macros.push_back (std::move (m));
        }
        refresh();
    }

    MacroRail::~MacroRail() = default;

    void MacroRail::refresh()
    {
        for (int i = 0; i < (int) macros.size(); ++i)
        {
            auto& m = *macros[(size_t) i];
            auto text = state.state.getProperty (param::macroNameProperty (i)).toString();
            if (text.isEmpty())
                text = "Macro " + juce::String (i + 1);
            if (text != m.shownName && ! m.name.isBeingEdited())
            {
                m.shownName = text;
                m.name.setText (text, juce::dontSendNotification);
            }
        }
    }

    void MacroRail::paint (juce::Graphics& g)
    {
        paintPanel (g, getLocalBounds(), theme::forSource (param::srcMacro1), "MACROS");
    }

    void MacroRail::resized()
    {
        auto area = getLocalBounds().withTrimmedTop (28).reduced (4, 0);
        const int cellH = area.getHeight() / (int) macros.size();
        for (auto& m : macros)
        {
            auto cell = area.removeFromTop (cellH);
            m->name.setBounds (cell.removeFromBottom (18).withTrimmedBottom (2));
            m->chip.setBounds (cell.getX(), cell.getY() + 1, 28, 15);
            const int size = juce::jmin (cell.getHeight(), 58);
            m->knob.setBounds (cell.removeFromBottom (size).withSizeKeepingCentre (size, size).translated (6, 0));
        }
    }
}
