#pragma once

// Custom controls: the brass rotary knob, the option selector, the illuminated
// switch and the tab strip.

#include "../DSP/Params.h"
#include "Theme.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <functional>
#include <memory>

namespace mkdub::ui
{

// Widgets that mirror a parameter need to re-read it when something other than
// the editor changes it (MIDI learn writes the parameter atomic directly).
struct ParameterRefresher
{
    virtual ~ParameterRefresher() = default;
    virtual void refreshFromParameter() = 0;
};

// The editor installs these so a knob can offer MIDI learn on its context menu
// without the widget layer depending on the processor class.
struct MidiLearnHooks
{
    std::function<void (int)> learn;
    std::function<void (int)> clear;
    std::function<int (int)> query;
};

inline MidiLearnHooks midiLearnHooks;

class DubKnob final : public juce::Slider, public ParameterRefresher
{
public:
    DubKnob (juce::AudioProcessorValueTreeState& state, Param param, const juce::String& label = {});

    void paint (juce::Graphics& g) override;
    void mouseEnter (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void refreshFromParameter() override;

    void setAccent (juce::Colour c) { accent = c; repaint(); }

private:
    Param param;
    juce::String labelText;
    juce::Colour accent = Palette::amber;
    bool hovering = false;
    std::atomic<float>* valueSource = nullptr;

    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DubKnob)
};

class DubChoice final : public juce::Component, public juce::SettableTooltipClient,
                        public ParameterRefresher
{
public:
    DubChoice (juce::AudioProcessorValueTreeState& state, Param param, const juce::String& label = {});

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void refreshFromParameter() override;
    void setAccent (juce::Colour c) { accent = c; repaint(); }

private:
    Param param;
    juce::String labelText;
    juce::Colour accent = Palette::amber;
    bool hovering = false;
    float currentValue = 0.0f;
    std::atomic<float>* valueSource = nullptr;

    std::unique_ptr<juce::ParameterAttachment> attachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DubChoice)
};

class LedButton final : public juce::Button, public ParameterRefresher
{
public:
    LedButton (juce::AudioProcessorValueTreeState& state, Param param, const juce::String& label,
               juce::Colour onColour = Palette::amber);

    void paintButton (juce::Graphics& g, bool highlighted, bool down) override;
    void refreshFromParameter() override;

private:
    Param param;
    juce::String labelText;
    juce::Colour onColour;
    std::atomic<float>* valueSource = nullptr;

    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> attachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LedButton)
};

class TabBar final : public juce::Component
{
public:
    TabBar() = default;

    void setTabs (juce::StringArray tabNames);
    void setActive (int index, bool notify = false);
    int getActive() const noexcept { return active; }

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseMove (const juce::MouseEvent& e) override;
    void mouseExit (const juce::MouseEvent& e) override;

    std::function<void (int)> onTabChanged;

private:
    juce::StringArray names;
    int active = 0;
    int hovered = -1;

    juce::Rectangle<int> tabBounds (int index) const;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TabBar)
};

} // namespace mkdub::ui
