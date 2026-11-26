#pragma once

// Factory functions for the tabbed parameter pages. Each page is a plain
// component built from knob sections, so the editor only has to place the page
// in a card and switch visibility.

#include <juce_audio_processors/juce_audio_processors.h>

namespace mkdub
{
class DubEngine;
}

namespace mkdub::ui
{

juce::Component* createSynthPage (juce::AudioProcessorValueTreeState& state);
juce::Component* createFilterPage (juce::AudioProcessorValueTreeState& state);
juce::Component* createVoicePage (juce::AudioProcessorValueTreeState& state);

juce::Component* createSpacePage (juce::AudioProcessorValueTreeState& state);
juce::Component* createModFxPage (juce::AudioProcessorValueTreeState& state);
juce::Component* createLfoPage (juce::AudioProcessorValueTreeState& state);
juce::Component* createColourPage (juce::AudioProcessorValueTreeState& state);
juce::Component* createMatrixPage (juce::AudioProcessorValueTreeState& state);

} // namespace mkdub::ui
