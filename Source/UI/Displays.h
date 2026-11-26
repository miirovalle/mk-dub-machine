#pragma once

// Analyser and meter components. All of them pull from the engine's lock-free
// telemetry on a 30 Hz timer, so the audio thread never waits for the UI and the
// UI never allocates inside paint().

#include "../DSP/DubEngine.h"
#include "Theme.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

namespace mkdub::ui
{

class ScopeDisplay final : public juce::Component, private juce::Timer
{
public:
    explicit ScopeDisplay (const DubEngine& engine);
    ~ScopeDisplay() override;

    void paint (juce::Graphics& g) override;
    void visibilityChanged() override;

private:
    void timerCallback() override;

    const DubEngine& engine;
    std::vector<float> samples;
    std::vector<float> smoothed;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ScopeDisplay)
};

class EchoVisualiser final : public juce::Component, private juce::Timer
{
public:
    explicit EchoVisualiser (const DubEngine& engine);
    ~EchoVisualiser() override;

    void paint (juce::Graphics& g) override;
    void visibilityChanged() override;

private:
    void timerCallback() override;

    const DubEngine& engine;
    float headTimes[3] { 0.1f, 0.2f, 0.3f };
    float feedback = 0.5f;
    float energy = 0.0f;
    float phase = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EchoVisualiser)
};

class LevelMeter final : public juce::Component, private juce::Timer
{
public:
    explicit LevelMeter (const DubEngine& engine);
    ~LevelMeter() override;

    void paint (juce::Graphics& g) override;
    void visibilityChanged() override;

private:
    void timerCallback() override;

    const DubEngine& engine;
    float levelL = 0.0f, levelR = 0.0f;
    float holdL = 0.0f, holdR = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LevelMeter)
};

// Draws the transfer shape of the current filter setting - an analogue-style
// response readout for the filter page.
class FilterCurve final : public juce::Component, private juce::Timer
{
public:
    explicit FilterCurve (juce::AudioProcessorValueTreeState& state);
    ~FilterCurve() override;

    void paint (juce::Graphics& g) override;
    void visibilityChanged() override;

private:
    void timerCallback() override;

    juce::AudioProcessorValueTreeState& apvts;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FilterCurve)
};

} // namespace mkdub::ui
