#pragma once

#include "PluginProcessor.h"
#include "UI/Displays.h"
#include "UI/Theme.h"
#include "UI/Widgets.h"

#include <juce_audio_utils/juce_audio_utils.h>

class DubMachineAudioProcessorEditor final : public juce::AudioProcessorEditor,
                                             private juce::Timer
{
public:
    explicit DubMachineAudioProcessorEditor (DubMachineAudioProcessor&);
    ~DubMachineAudioProcessorEditor() override;

    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    class Canvas;

    void timerCallback() override;
    void paintCanvas (juce::Graphics& g);

    void showPresetMenu();
    void savePreset();
    void loadPreset();
    void refreshPresetLabel();
    void setLeftPage (int index);
    void setRightPage (int index);
    void refreshWidgets (juce::Component& parent);

    void addConsoleKnob (mkdub::Param p, juce::Rectangle<int> bounds);
    void addConsoleChoice (mkdub::Param p, juce::Rectangle<int> bounds, const juce::String& label);
    void addConsoleSwitch (mkdub::Param p, juce::Rectangle<int> bounds, const juce::String& label,
                           juce::Colour colour);

    DubMachineAudioProcessor& processor;
    mkdub::ui::DubLookAndFeel lookAndFeel;
    juce::TooltipWindow tooltip { this, 900 };

    std::unique_ptr<Canvas> canvas;

    juce::TextButton prevButton { "<" }, nextButton { ">" }, presetButton { "Presets" };
    juce::TextButton saveButton { "SAVE" }, loadButton { "LOAD" }, learnButton { "LEARN" };
    juce::Label statusLabel;

    mkdub::ui::TabBar leftTabs, rightTabs;
    std::unique_ptr<juce::Component> synthPage, filterPage, voicePage;
    std::unique_ptr<juce::Component> spacePage, modFxPage, lfoPage, colourPage, matrixPage;

    std::unique_ptr<mkdub::ui::ScopeDisplay> scope;
    std::unique_ptr<mkdub::ui::EchoVisualiser> echoViz;
    std::unique_ptr<mkdub::ui::LevelMeter> meter;
    std::unique_ptr<juce::MidiKeyboardComponent> keyboard;

    std::vector<std::unique_ptr<mkdub::ui::DubKnob>> consoleKnobs;
    std::vector<std::unique_ptr<mkdub::ui::DubChoice>> consoleChoices;
    std::vector<std::unique_ptr<mkdub::ui::LedButton>> consoleSwitches;

    int leftPageIndex = 0;
    int rightPageIndex = 0;
    uint32_t lastMidiActivity = 0;
    int statusTicks = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DubMachineAudioProcessorEditor)
};
