#include "Pages.h"

#include "../DSP/Params.h"
#include "Displays.h"
#include "Widgets.h"

#include <memory>
#include <vector>

namespace mkdub::ui
{

namespace
{
    // -----------------------------------------------------------------------
    // A row of knobs with a caption. Cells are evenly distributed.
    // -----------------------------------------------------------------------
    class KnobSection final : public juce::Component
    {
    public:
        KnobSection (juce::AudioProcessorValueTreeState& state,
                     std::initializer_list<Param> params, int columns, juce::String captionText,
                     juce::Colour accent = Palette::amber)
            : columns (juce::jmax (1, columns)), caption (std::move (captionText))
        {
            for (auto p : params)
            {
                auto knob = std::make_unique<DubKnob> (state, p);
                knob->setAccent (accent);
                addAndMakeVisible (*knob);
                knobs.push_back (std::move (knob));
            }
        }

        void resized() override
        {
            auto area = getLocalBounds().reduced (2, 1);

            if (caption.isNotEmpty())
                area.removeFromTop (12);

            const int n = (int) knobs.size();

            if (n == 0)
                return;

            const int cols = juce::jmin (columns, n);
            const int rows = (n + cols - 1) / cols;
            const int cellW = area.getWidth() / cols;
            const int cellH = area.getHeight() / juce::jmax (1, rows);

            for (int i = 0; i < n; ++i)
            {
                const int col = i % cols;
                const int row = i / cols;
                knobs[(size_t) i]->setBounds (area.getX() + col * cellW, area.getY() + row * cellH,
                                              cellW, cellH);
            }
        }

        void paint (juce::Graphics& g) override
        {
            if (caption.isEmpty())
                return;

            g.setColour (Palette::brass.withAlpha (0.85f));
            g.setFont (labelFont (9.4f));
            g.drawText (caption.toUpperCase(), getLocalBounds().reduced (4, 1),
                        juce::Justification::topLeft, false);

            g.setColour (Palette::edge.withAlpha (0.7f));
            g.drawHorizontalLine (11, 4.0f, (float) getWidth() - 4.0f);
        }

        void setCaption (juce::String text) { caption = std::move (text); repaint(); }

    private:
        std::vector<std::unique_ptr<DubKnob>> knobs;
        int columns;
        juce::String caption;
    };

    // -----------------------------------------------------------------------
    // A stacked page of weighted sections.
    // -----------------------------------------------------------------------
    class Page final : public juce::Component
    {
    public:
        template <typename T>
        T& add (std::unique_ptr<T> section, float weight)
        {
            auto* raw = section.get();
            entries.push_back ({ std::move (section), weight });
            addAndMakeVisible (*raw);
            return *raw;
        }

        void resized() override
        {
            float total = 0.0f;

            for (auto& e : entries)
                total += e.weight;

            if (total <= 0.0f)
                return;

            const int gap = 4;
            int y = getLocalBounds().getY();
            const int usable = getHeight() - gap * (int) (entries.size() - 1);

            for (size_t i = 0; i < entries.size(); ++i)
            {
                const int h = (i + 1 == entries.size())
                            ? getLocalBounds().getBottom() - y
                            : juce::roundToInt ((float) usable * entries[i].weight / total);

                entries[i].component->setBounds (getLocalBounds().getX(), y, getWidth(), h);
                y += h + gap;
            }
        }

    private:
        struct Entry
        {
            std::unique_ptr<juce::Component> component;
            float weight;
        };

        std::vector<Entry> entries;
    };

    // -----------------------------------------------------------------------
    // Mod matrix: six slots of source / destination / amount.
    // -----------------------------------------------------------------------
    class MatrixSection final : public juce::Component
    {
    public:
        explicit MatrixSection (juce::AudioProcessorValueTreeState& state)
        {
            for (int slot = 0; slot < kNumMatrixSlots; ++slot)
            {
                auto src = std::make_unique<DubChoice> (state, (Param) ((int) Param::matrixSrc1 + slot * 3),
                                                        "Source");
                auto dst = std::make_unique<DubChoice> (state, (Param) ((int) Param::matrixDst1 + slot * 3),
                                                        "Target");
                auto amt = std::make_unique<DubKnob> (state, (Param) ((int) Param::matrixAmt1 + slot * 3));

                addAndMakeVisible (*src);
                addAndMakeVisible (*dst);
                addAndMakeVisible (*amt);

                sources.push_back (std::move (src));
                dests.push_back (std::move (dst));
                amounts.push_back (std::move (amt));
            }
        }

        void resized() override
        {
            auto area = getLocalBounds().reduced (6, 4);
            area.removeFromTop (14);

            const int rowH = area.getHeight() / kNumMatrixSlots;
            const int numW = juce::jmax (54, area.getWidth() / 9);
            const int amountW = juce::jmax (56, area.getWidth() / 7);

            for (int i = 0; i < kNumMatrixSlots; ++i)
            {
                auto row = area.removeFromTop (rowH).reduced (0, 2);
                row.removeFromLeft (numW);

                const int choiceW = juce::jmax (60, (row.getWidth() - amountW - 8) / 2);
                sources[(size_t) i]->setBounds (row.removeFromLeft (choiceW).reduced (2, 0));
                dests[(size_t) i]->setBounds (row.removeFromLeft (choiceW).reduced (2, 0));
                amounts[(size_t) i]->setBounds (row.reduced (2, 0));
            }
        }

        void paint (juce::Graphics& g) override
        {
            g.setColour (Palette::brass.withAlpha (0.85f));
            g.setFont (labelFont (9.4f));
            g.drawText ("MODULATION MATRIX", getLocalBounds().reduced (6, 2),
                        juce::Justification::topLeft, false);

            auto area = getLocalBounds().reduced (6, 4);
            area.removeFromTop (14);
            const int rowH = area.getHeight() / kNumMatrixSlots;
            const int numW = juce::jmax (54, area.getWidth() / 9);

            g.setFont (labelFont (9.0f));

            for (int i = 0; i < kNumMatrixSlots; ++i)
            {
                auto row = area.removeFromTop (rowH).reduced (0, 2);

                g.setColour (Palette::textFaint);
                g.drawText ("SLOT " + juce::String (i + 1), row.removeFromLeft (numW),
                            juce::Justification::centredLeft, false);
            }
        }

    private:
        std::vector<std::unique_ptr<DubChoice>> sources, dests;
        std::vector<std::unique_ptr<DubKnob>> amounts;
    };

} // namespace

// ---------------------------------------------------------------------------
// Left column pages
// ---------------------------------------------------------------------------

juce::Component* createSynthPage (juce::AudioProcessorValueTreeState& state)
{
    auto page = std::make_unique<Page>();

    page->add (std::make_unique<KnobSection> (state,
        std::initializer_list<Param> { Param::osc1Wave, Param::osc1Level, Param::osc1Pw,
                                       Param::osc1Oct, Param::osc1Semi, Param::osc1Fine },
        4, "Oscillator 1"), 1.9f);

    page->add (std::make_unique<KnobSection> (state,
        std::initializer_list<Param> { Param::osc2Wave, Param::osc2Level, Param::osc2Oct,
                                       Param::osc2Semi, Param::osc2Fine, Param::fmAmount,
                                       Param::fmRatio },
        4, "Oscillator 2 / FM"), 2.2f);

    page->add (std::make_unique<KnobSection> (state,
        std::initializer_list<Param> { Param::subLevel, Param::subOct, Param::noiseLevel,
                                       Param::noiseColor, Param::ringMod },
        4, "Sub / Noise / Ring"), 1.9f);

    page->add (std::make_unique<KnobSection> (state,
        std::initializer_list<Param> { Param::unisonVoices, Param::unisonDetune,
                                       Param::unisonSpread, Param::drift, Param::transpose },
        4, "Unison / Drift"), 1.5f);

    return page.release();
}

juce::Component* createFilterPage (juce::AudioProcessorValueTreeState& state)
{
    auto page = std::make_unique<Page>();

    page->add (std::make_unique<KnobSection> (state,
        std::initializer_list<Param> { Param::cutoff, Param::resonance, Param::filterDrive,
                                       Param::envAmount, Param::keyTrack, Param::filterType },
        4, "Ladder Filter", Palette::amber), 2.0f);

    page->add (std::make_unique<FilterCurve> (state), 0.7f);

    page->add (std::make_unique<KnobSection> (state,
        std::initializer_list<Param> { Param::filterEnvA, Param::filterEnvD,
                                       Param::filterEnvS, Param::filterEnvR },
        4, "Filter Envelope"), 1.0f);

    page->add (std::make_unique<KnobSection> (state,
        std::initializer_list<Param> { Param::ampEnvA, Param::ampEnvD,
                                       Param::ampEnvS, Param::ampEnvR },
        4, "Amplifier Envelope"), 1.0f);

    return page.release();
}

juce::Component* createVoicePage (juce::AudioProcessorValueTreeState& state)
{
    auto page = std::make_unique<Page>();

    page->add (std::make_unique<KnobSection> (state,
        std::initializer_list<Param> { Param::polyMode, Param::polyphony, Param::glideTime,
                                       Param::pitchBendRange, Param::velSens },
        4, "Voicing", Palette::amber), 1.2f);

    page->add (std::make_unique<KnobSection> (state,
        std::initializer_list<Param> { Param::chordOn, Param::chordType, Param::chordOctaves,
                                       Param::chordInversion, Param::chordStrum,
                                       Param::chordSpread },
        4, "Dub Chord Generator", Palette::amber), 1.6f);

    page->add (std::make_unique<KnobSection> (state,
        std::initializer_list<Param> { Param::masterTune, Param::stereoWidth, Param::bassMono },
        3, "Tuning and Space"), 1.1f);

    return page.release();
}

// ---------------------------------------------------------------------------
// Right column pages
// ---------------------------------------------------------------------------

juce::Component* createSpacePage (juce::AudioProcessorValueTreeState& state)
{
    auto page = std::make_unique<Page>();

    page->add (std::make_unique<KnobSection> (state,
        std::initializer_list<Param> { Param::reverbMode, Param::reverbSend, Param::reverbReturn,
                                       Param::reverbSize, Param::reverbDamp, Param::reverbPreDelay,
                                       Param::reverbShimmer, Param::reverbWidth, Param::reverbMod },
        3, "Reverb", Palette::amber), 3.0f);

    page->add (std::make_unique<KnobSection> (state,
        std::initializer_list<Param> { Param::lfo2Rate, Param::modDepthDelay },
        2, "Reverb Motion"), 0.8f);

    return page.release();
}

juce::Component* createModFxPage (juce::AudioProcessorValueTreeState& state)
{
    auto page = std::make_unique<Page>();

    page->add (std::make_unique<KnobSection> (state,
        std::initializer_list<Param> { Param::chorusRate, Param::chorusDepth, Param::chorusMix },
        3, "Chorus", Palette::amber), 1.0f);

    page->add (std::make_unique<KnobSection> (state,
        std::initializer_list<Param> { Param::vibratoRate, Param::vibratoDepth, Param::vibratoMix },
        3, "Vibrato"), 1.0f);

    page->add (std::make_unique<KnobSection> (state,
        std::initializer_list<Param> { Param::phaserRate, Param::phaserDepth,
                                       Param::phaserFeedback, Param::phaserMix },
        4, "Phaser"), 1.2f);

    page->add (std::make_unique<KnobSection> (state,
        std::initializer_list<Param> { Param::flangerRate, Param::flangerDepth,
                                       Param::flangerFeedback, Param::flangerMix },
        4, "Flanger"), 1.2f);

    return page.release();
}

juce::Component* createLfoPage (juce::AudioProcessorValueTreeState& state)
{
    auto page = std::make_unique<Page>();

    page->add (std::make_unique<KnobSection> (state,
        std::initializer_list<Param> { Param::lfo1Shape, Param::lfo1Rate, Param::lfo1Sync,
                                       Param::lfo1Div },
        4, "LFO 1", Palette::amber), 1.0f);

    page->add (std::make_unique<KnobSection> (state,
        std::initializer_list<Param> { Param::lfo2Shape, Param::lfo2Rate, Param::lfo2Sync,
                                       Param::lfo2Div },
        4, "LFO 2"), 1.0f);

    page->add (std::make_unique<KnobSection> (state,
        std::initializer_list<Param> { Param::lfo3Shape, Param::lfo3Rate, Param::lfo3Sync,
                                       Param::lfo3Div },
        4, "LFO 3"), 1.0f);

    page->add (std::make_unique<KnobSection> (state,
        std::initializer_list<Param> { Param::randomAmount, Param::randomRate, Param::envFollowAmount,
                                       Param::modDepthFilter, Param::modDepthPitch,
                                       Param::modDepthDelay, Param::modDepthAmp },
        4, "Random / Env / Depth"), 1.5f);

    return page.release();
}

juce::Component* createColourPage (juce::AudioProcessorValueTreeState& state)
{
    auto page = std::make_unique<Page>();

    page->add (std::make_unique<KnobSection> (state,
        std::initializer_list<Param> { Param::satType, Param::satDrive, Param::satMix },
        3, "Saturation", Palette::amber), 1.0f);

    page->add (std::make_unique<KnobSection> (state,
        std::initializer_list<Param> { Param::crushBits, Param::crushRate, Param::crushMix },
        3, "Bit Crusher"), 1.0f);

    page->add (std::make_unique<KnobSection> (state,
        std::initializer_list<Param> { Param::shiftHz, Param::shiftMix },
        2, "Frequency Shifter"), 0.9f);

    page->add (std::make_unique<KnobSection> (state,
        std::initializer_list<Param> { Param::masterGain, Param::limiterOn, Param::oversample },
        3, "Master"), 1.0f);

    return page.release();
}

juce::Component* createMatrixPage (juce::AudioProcessorValueTreeState& state)
{
    auto page = std::make_unique<Page>();
    page->add (std::make_unique<MatrixSection> (state), 1.0f);
    return page.release();
}

} // namespace mkdub::ui
