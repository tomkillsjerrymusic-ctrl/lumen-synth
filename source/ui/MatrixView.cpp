#include "MatrixView.h"
#include "Theme.h"

namespace lumen
{
    void BipolarBar::paint (juce::Graphics& g)
    {
        auto b = getLocalBounds().toFloat();
        g.setColour (theme::background);
        g.fillRoundedRectangle (b, 4.0f);

        const float v = (float) getValue();
        const float cx = b.getCentreX();
        const float x = b.getX() + (float) valueToProportionOfLength (v) * b.getWidth();
        g.setColour (fill);
        g.fillRoundedRectangle (juce::Rectangle<float> (juce::jmin (cx, x), b.getY() + 3.0f, std::abs (x - cx), b.getHeight() - 6.0f), 3.0f);

        g.setColour (theme::panelEdge.brighter (0.4f));
        g.drawVerticalLine ((int) cx, b.getY() + 2.0f, b.getBottom() - 2.0f);

        g.setColour (theme::text);
        g.setFont (juce::FontOptions (13.0f));
        g.drawText (getTextFromValue (v), b.reduced (8.0f, 0.0f), v < 0 ? juce::Justification::centredRight : juce::Justification::centredLeft);
    }

    MatrixView::MatrixView (juce::AudioProcessorValueTreeState& state, ModMatrix& m) : matrix (m)
    {
        const auto sources = param::modSourceNames();
        const auto targets = param::modTargetChoices();

        for (int i = 0; i < param::numModSlots; ++i)
        {
            auto row = std::make_unique<Row>();
            row->source.addItemList (sources, 1);
            row->target.addItemList (targets, 1);
            row->source.setTitle ("Mod " + juce::String (i + 1) + " Source");
            row->target.setTitle ("Mod " + juce::String (i + 1) + " Target");
            row->amount.setTitle ("Mod " + juce::String (i + 1) + " Amount");
            row->clear.setTooltip ("Clear this slot");

            row->srcAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (state, param::mod (i, "src"), row->source);
            row->tgtAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (state, param::mod (i, "tgt"), row->target);
            row->amtAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (state, param::mod (i, "amt"), row->amount);
            row->amount.setDoubleClickReturnValue (true, 0.0);
            row->amount.textFromValueFunction = [] (double v) { return (v >= 0 ? "+" : "") + juce::String (juce::roundToInt (v * 100.0)) + "%"; };

            row->clear.onClick = [this, i] { matrix.clear (i); };

            addAndMakeVisible (row->source);
            addAndMakeVisible (row->target);
            addAndMakeVisible (row->amount);
            addAndMakeVisible (row->clear);
            rows.push_back (std::move (row));
        }
    }

    MatrixView::~MatrixView() = default;

    void MatrixView::refresh()
    {
        for (int i = 0; i < (int) rows.size(); ++i)
        {
            auto& r = *rows[(size_t) i];
            const int s = matrix.sourceOf (i);
            if (s != r.lastSource)
            {
                r.lastSource = s;
                r.amount.fill = theme::forSource (s).withAlpha (s == 0 ? 0.3f : 0.6f);
                r.amount.repaint();
                r.source.setColour (juce::ComboBox::arrowColourId, theme::forSource (s));
                repaint();
            }
        }
    }

    void MatrixView::paint (juce::Graphics& g)
    {
        auto b = getLocalBounds().toFloat().reduced (1.0f);
        g.setColour (theme::panel);
        g.fillRoundedRectangle (b, 8.0f);
        g.setColour (theme::panelEdge);
        g.drawRoundedRectangle (b, 8.0f, 1.0f);

        auto header = getLocalBounds().reduced (16, 0).removeFromTop (40);
        g.setColour (theme::text);
        g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
        g.drawText ("MODULATION MATRIX", header, juce::Justification::centredLeft);
        g.setColour (theme::textDim);
        g.setFont (juce::FontOptions (12.0f));
        g.drawText ("Tip: drag a source chip onto any knob on the Synth page; it lands in the first free slot here.",
                    header, juce::Justification::centredRight);

        for (int i = 0; i < (int) rows.size(); ++i)
        {
            const auto rb = rows[(size_t) i]->source.getBounds();
            const auto dot = juce::Rectangle<float> (10.0f, 10.0f).withCentre ({ (float) rb.getX() - 30.0f, (float) rb.getCentreY() });
            g.setColour (theme::forSource (rows[(size_t) i]->lastSource));
            g.fillEllipse (dot);
            g.setColour (theme::textDim);
            g.setFont (juce::FontOptions (12.0f));
            g.drawText (juce::String (i + 1), juce::Rectangle<int> (rb.getX() - 22, rb.getY(), 18, rb.getHeight()), juce::Justification::centredRight);
        }
    }

    void MatrixView::resized()
    {
        auto area = getLocalBounds().reduced (16, 8);
        area.removeFromTop (36);
        area.removeFromLeft (44);

        const int rowH = juce::jmin (30, area.getHeight() / (int) rows.size());
        for (auto& r : rows)
        {
            auto row = area.removeFromTop (rowH).reduced (0, 3);
            r->source.setBounds (row.removeFromLeft (150));
            row.removeFromLeft (8);
            r->target.setBounds (row.removeFromLeft (220));
            row.removeFromLeft (8);
            r->clear.setBounds (row.removeFromRight (28));
            row.removeFromRight (8);
            r->amount.setBounds (row);
        }
    }
}
