#include "Displays.h"

namespace mkdub::ui
{

// ---------------------------------------------------------------------------
// ScopeDisplay
// ---------------------------------------------------------------------------

ScopeDisplay::ScopeDisplay (const DubEngine& e) : engine (e)
{
    samples.assign (512, 0.0f);
    smoothed.assign (512, 0.0f);
    setInterceptsMouseClicks (false, false);
}

ScopeDisplay::~ScopeDisplay() { stopTimer(); }

void ScopeDisplay::visibilityChanged()
{
    if (isShowing())
        startTimerHz (30);
    else
        stopTimer();
}

void ScopeDisplay::timerCallback()
{
    engine.copyScope (samples.data(), (int) samples.size());

    // Slight smoothing keeps the trace from shimmering at 30 fps.
    for (size_t i = 0; i < samples.size(); ++i)
        smoothed[i] += 0.65f * (samples[i] - smoothed[i]);

    repaint();
}

void ScopeDisplay::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();

    g.setColour (juce::Colour (0xff0a0908));
    g.fillRoundedRectangle (bounds, 5.0f);

    g.setColour (Palette::amber.withAlpha (0.10f));

    for (int i = 1; i < 4; ++i)
    {
        const float y = bounds.getY() + bounds.getHeight() * (float) i / 4.0f;
        g.drawHorizontalLine (juce::roundToInt (y), bounds.getX() + 4.0f, bounds.getRight() - 4.0f);
    }

    for (int i = 1; i < 8; ++i)
    {
        const float x = bounds.getX() + bounds.getWidth() * (float) i / 8.0f;
        g.drawVerticalLine (juce::roundToInt (x), bounds.getY() + 4.0f, bounds.getBottom() - 4.0f);
    }

    juce::Path path;
    const float midY = bounds.getCentreY();
    const float halfH = bounds.getHeight() * 0.46f;
    const int n = (int) smoothed.size();

    for (int i = 0; i < n; ++i)
    {
        const float x = bounds.getX() + bounds.getWidth() * (float) i / (float) (n - 1);
        const float y = midY - juce::jlimit (-1.2f, 1.2f, smoothed[(size_t) i]) * halfH;

        if (i == 0)
            path.startNewSubPath (x, y);
        else
            path.lineTo (x, y);
    }

    g.setColour (Palette::amber.withAlpha (0.20f));
    g.strokePath (path, juce::PathStrokeType (4.2f, juce::PathStrokeType::curved));

    g.setColour (Palette::amberHot);
    g.strokePath (path, juce::PathStrokeType (1.25f, juce::PathStrokeType::curved));

    g.setColour (Palette::textFaint);
    g.setFont (labelFont (8.5f));
    g.drawText ("OUTPUT", getLocalBounds().reduced (6, 3), juce::Justification::topRight, false);
}

// ---------------------------------------------------------------------------
// EchoVisualiser
// ---------------------------------------------------------------------------

EchoVisualiser::EchoVisualiser (const DubEngine& e) : engine (e)
{
    setInterceptsMouseClicks (false, false);
}

EchoVisualiser::~EchoVisualiser() { stopTimer(); }

void EchoVisualiser::visibilityChanged()
{
    if (isShowing())
        startTimerHz (30);
    else
        stopTimer();
}

void EchoVisualiser::timerCallback()
{
    for (int i = 0; i < 3; ++i)
        headTimes[i] = engine.getHeadTime (i);

    feedback = engine.getFeedbackValue();
    energy = engine.getEchoEnergy();

    // The sweep speed follows the echo time so the animation reads as the delay.
    const float cycle = juce::jmax (0.35f, headTimes[2] * 2.0f);
    phase += (1.0f / 30.0f) / cycle;

    if (phase >= 1.0f)
        phase -= 1.0f;

    repaint();
}

void EchoVisualiser::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();

    g.setColour (juce::Colour (0xff0a0908));
    g.fillRoundedRectangle (bounds, 5.0f);
    g.setColour (Palette::edge.withAlpha (0.7f));
    g.drawRoundedRectangle (bounds.reduced (0.5f), 5.0f, 1.0f);

    auto strip = bounds.reduced (10.0f, 12.0f);
    const float tapeY = strip.getCentreY();

    // Tape.
    juce::ColourGradient tape (juce::Colour (0xff241f1a), strip.getX(), tapeY,
                               juce::Colour (0xff191512), strip.getRight(), tapeY, false);
    g.setGradientFill (tape);
    g.fillRoundedRectangle (strip.withHeight (14.0f).withCentre ({ strip.getCentreX(), tapeY }), 3.0f);

    g.setColour (Palette::brassDark.withAlpha (0.55f));
    g.drawRoundedRectangle (strip.withHeight (14.0f).withCentre ({ strip.getCentreX(), tapeY }), 3.0f, 1.0f);

    const float maxTime = juce::jmax (0.05f, headTimes[2] * 1.05f);

    auto timeToX = [strip, maxTime] (float seconds)
    {
        return strip.getX() + strip.getWidth() * juce::jlimit (0.0f, 1.0f, seconds / maxTime);
    };

    // Repeat ticks: each echo generation, fading with feedback.
    for (int head = 0; head < 3; ++head)
    {
        const float t0 = headTimes[head];

        if (t0 <= 0.0005f)
            continue;

        float alpha = 0.85f;
        float time = t0;

        for (int rep = 0; rep < 7; ++rep)
        {
            const float x = timeToX (time);

            if (x > strip.getRight() - 2.0f)
                break;

            g.setColour (Palette::amber.withAlpha (juce::jmax (0.05f, alpha) * 0.85f));
            g.fillRoundedRectangle (juce::Rectangle<float> (2.4f, 8.0f).withCentre ({ x, tapeY }), 1.0f);

            alpha *= juce::jlimit (0.0f, 0.98f, feedback);
            time += t0;
        }
    }

    // Heads.
    static const char* const headNames[3] = { "1", "2", "3" };

    for (int head = 0; head < 3; ++head)
    {
        const float x = timeToX (headTimes[head]);
        auto headArea = juce::Rectangle<float> (18.0f, 22.0f).withCentre ({ x, tapeY - 16.0f });

        g.setColour (juce::Colour (0xff2b2520));
        g.fillRoundedRectangle (headArea, 3.0f);
        g.setColour (Palette::brass.withAlpha (0.65f));
        g.drawRoundedRectangle (headArea.reduced (0.5f), 3.0f, 1.0f);

        g.setColour (Palette::amberHot);
        g.setFont (labelFont (9.0f));
        g.drawText (headNames[head], headArea, juce::Justification::centred, false);

        g.setColour (Palette::brassDark);
        g.fillRect (juce::Rectangle<float> (1.6f, 8.0f).withCentre ({ x, tapeY - 6.0f }));
    }

    // Playhead sweeping at the echo time.
    const float px = strip.getX() + strip.getWidth() * phase;
    g.setColour (Palette::amberHot.withAlpha (0.35f + 0.5f * juce::jlimit (0.0f, 1.0f, energy)));
    g.fillRect (juce::Rectangle<float> (1.4f, 16.0f).withCentre ({ px, tapeY }));
    g.setColour (Palette::amber.withAlpha (0.12f));
    g.fillRect (juce::Rectangle<float> (1.4f, 16.0f).withCentre ({ px, tapeY }).expanded (4.0f, 6.0f));

    // Feedback readout.
    g.setColour (feedback > 1.0f ? Palette::red : Palette::textDim);
    g.setFont (valueFont (9.5f));
    g.drawText (juce::String (juce::roundToInt (feedback * 100.0f)) + "%",
                getLocalBounds().reduced (8, 4), juce::Justification::bottomRight, false);
}

// ---------------------------------------------------------------------------
// LevelMeter
// ---------------------------------------------------------------------------

LevelMeter::LevelMeter (const DubEngine& e) : engine (e)
{
    setInterceptsMouseClicks (false, false);
}

LevelMeter::~LevelMeter() { stopTimer(); }

void LevelMeter::visibilityChanged()
{
    if (isShowing())
        startTimerHz (30);
    else
        stopTimer();
}

void LevelMeter::timerCallback()
{
    auto toDisplay = [] (float linear)
    {
        // -60 dB .. 0 dB mapped onto 0..1.
        return juce::jlimit (0.0f, 1.0f, (juce::Decibels::gainToDecibels (linear, -60.0f) + 60.0f) / 60.0f);
    };

    levelL = toDisplay (engine.getPeakL());
    levelR = toDisplay (engine.getPeakR());

    holdL = juce::jmax (levelL, holdL - 0.008f);
    holdR = juce::jmax (levelR, holdR - 0.008f);

    repaint();
}

void LevelMeter::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds();
    auto label = bounds.removeFromLeft (14);

    g.setColour (Palette::textFaint);
    g.setFont (labelFont (8.5f));
    g.drawText ("L", label.withHeight (label.getHeight() / 2), juce::Justification::centred, false);
    g.drawText ("R", label.withTrimmedTop (label.getHeight() / 2), juce::Justification::centred, false);

    auto drawBar = [&g] (juce::Rectangle<int> area, float level, float hold)
    {
        g.setColour (juce::Colour (0xff0a0908));
        g.fillRoundedRectangle (area.toFloat(), 2.0f);

        const int segments = 22;
        const float segH = (float) area.getHeight() / (float) segments;

        for (int i = 0; i < segments; ++i)
        {
            const float t = (float) i / (float) (segments - 1);
            const bool lit = t <= level;

            if (! lit)
                continue;

            juce::Colour colour = t < 0.62f ? Palette::green
                                 : (t < 0.86f ? Palette::amber : Palette::red);
            g.setColour (colour.withAlpha (0.85f));
            g.fillRect (juce::Rectangle<float> ((float) area.getX(),
                                                (float) area.getBottom() - (float) (i + 1) * segH + 1.0f,
                                                (float) area.getWidth(), segH - 2.0f));
        }

        if (hold > 0.02f)
        {
            const float y = (float) area.getBottom() - hold * (float) area.getHeight();
            g.setColour (hold > 0.95f ? Palette::red : Palette::amberHot);
            g.fillRect (juce::Rectangle<float> ((float) area.getX(), y, (float) area.getWidth(), 1.6f));
        }
    };

    const int gap = 4;
    const int barW = (bounds.getWidth() - gap) / 2;
    drawBar (bounds.withWidth (barW), levelL, holdL);
    drawBar (bounds.withTrimmedLeft (barW + gap), levelR, holdR);
}

// ---------------------------------------------------------------------------
// FilterCurve
// ---------------------------------------------------------------------------

FilterCurve::FilterCurve (juce::AudioProcessorValueTreeState& state) : apvts (state)
{
    setInterceptsMouseClicks (false, false);
}

FilterCurve::~FilterCurve() { stopTimer(); }

void FilterCurve::visibilityChanged()
{
    if (isShowing())
        startTimerHz (15);
    else
        stopTimer();
}

void FilterCurve::timerCallback()
{
    repaint();
}

void FilterCurve::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();

    g.setColour (juce::Colour (0xff0a0908));
    g.fillRoundedRectangle (bounds, 4.0f);
    g.setColour (Palette::edge.withAlpha (0.6f));
    g.drawRoundedRectangle (bounds.reduced (0.5f), 4.0f, 1.0f);

    auto get = [this] (Param p)
    {
        if (auto* v = apvts.getRawParameterValue (paramInfo (p).id))
            return v->load();

        return paramInfo (p).defaultValue;
    };

    const float cutoff = get (Param::cutoff);
    const float reso = get (Param::resonance);
    const int type = (int) std::lround (get (Param::filterType));

    const float minF = 20.0f, maxF = 20000.0f;
    const float logMin = std::log10 (minF), logMax = std::log10 (maxF);

    juce::Path path;
    const int steps = 96;

    for (int i = 0; i < steps; ++i)
    {
        const float t = (float) i / (float) (steps - 1);
        const float f = std::pow (10.0f, logMin + (logMax - logMin) * t);
        const float x = bounds.getX() + bounds.getWidth() * t;

        const float ratio = f / juce::jmax (20.0f, cutoff);
        float mag = 0.0f;

        switch (type)
        {
            case 0: mag = 1.0f / std::sqrt (1.0f + std::pow (ratio, 8.0f)); break;      // LP24
            case 1: mag = 1.0f / std::sqrt (1.0f + ratio * ratio); break;               // LP12
            case 2: mag = ratio / std::sqrt (1.0f + std::pow (ratio, 4.0f)); break;      // BP12
            case 3: mag = ratio * ratio / std::sqrt (1.0f + std::pow (ratio, 4.0f)); break; // HP12
            case 4: mag = std::pow (ratio, 2.0f) / std::sqrt (1.0f + std::pow (ratio, 8.0f)); break;
            default: mag = std::pow (ratio, 2.0f) / std::sqrt (1.0f + std::pow (ratio, 4.0f)); break;
        }

        // Resonance bump near the cutoff.
        const float octaves = std::log2 (juce::jmax (0.001f, ratio));
        mag *= 1.0f + reso * 2.2f * std::exp (-octaves * octaves * 6.0f);
        mag = juce::jlimit (0.0f, 1.35f, mag);

        const float y = bounds.getBottom() - bounds.getHeight() * (0.10f + 0.78f * mag);

        if (i == 0)
            path.startNewSubPath (x, y);
        else
            path.lineTo (x, y);
    }

    // Fill under the curve.
    juce::Path filled (path);
    filled.lineTo (bounds.getRight(), bounds.getBottom());
    filled.lineTo (bounds.getX(), bounds.getBottom());
    filled.closeSubPath();

    g.setColour (Palette::amber.withAlpha (0.07f));
    g.fillPath (filled);

    // Decade grid.
    g.setColour (Palette::textFaint.withAlpha (0.25f));

    for (float f : { 100.0f, 1000.0f, 10000.0f })
    {
        const float t = (std::log10 (f) - logMin) / (logMax - logMin);
        g.drawVerticalLine (juce::roundToInt (bounds.getX() + bounds.getWidth() * t),
                            bounds.getY() + 2.0f, bounds.getBottom() - 2.0f);
    }

    g.setColour (Palette::amber.withAlpha (0.9f));
    g.strokePath (path, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved));

    // Cutoff marker.
    const float ct = juce::jlimit (0.0f, 1.0f, (std::log10 (cutoff) - logMin) / (logMax - logMin));
    const float cx = bounds.getX() + bounds.getWidth() * ct;
    g.setColour (Palette::amberHot.withAlpha (0.35f));
    g.drawVerticalLine (juce::roundToInt (cx), bounds.getY() + 3.0f, bounds.getBottom() - 3.0f);
}

} // namespace mkdub::ui
