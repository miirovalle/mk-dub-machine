#pragma once

// JUCE wrapper for the dub engine: parameter tree, MIDI handling with MIDI
// learn, factory and user presets, host automation and state.

#include "../DSP/DubEngine.h"
#include "../DSP/Presets.h"

#include <juce_audio_processors/juce_audio_processors.h>

class DubMachineAudioProcessor final : public juce::AudioProcessor
{
public:
    static constexpr const char* kPluginName = "MK Dub Machine";

    DubMachineAudioProcessor();
    ~DubMachineAudioProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return kPluginName; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 24.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int index, const juce::String& newName) override;

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    // ---- presets ---------------------------------------------------------
    void loadFactoryPreset (int index);
    int getCurrentPresetIndex() const noexcept { return currentPresetIndex.load(); }
    juce::String getPresetName() const;
    juce::StringArray getFactoryPresetNames() const;
    bool savePresetToFile (const juce::File& file);
    bool loadPresetFromFile (const juce::File& file);
    static juce::File getUserPresetDirectory();

    // ---- MIDI learn ------------------------------------------------------
    void beginMidiLearn (int paramIndex);
    void endMidiLearn();
    bool isLearning (int paramIndex) const noexcept;
    int getMappedCc (int paramIndex) const noexcept;
    void clearMidiMapping (int paramIndex);
    juce::String getMidiLearnStatus() const;

    // Incremented whenever a CC moves a parameter, so the editor can re-sync.
    std::atomic<uint32_t> midiActivity { 0 };

    // ---- telemetry for the editor ---------------------------------------
    mkdub::DubEngine& getEngine() noexcept { return engine; }
    const mkdub::DubEngine& getEngine() const noexcept { return engine; }

    juce::AudioProcessorValueTreeState apvts;
    juce::MidiKeyboardState keyboardState;

    // Editor size persistence.
    int editorWidth = 1280, editorHeight = 800;

private:
    void updateParameterCache();
    void applyMidiMessage (const juce::MidiMessage& message);
    void writeParameterFromMidi (int paramIndex, float normalised);
    void addMidiMapToState (juce::ValueTree& tree);
    void restoreMidiMap (const juce::ValueTree& tree);
    void collectValues (float* dest) const;

    mkdub::DubEngine engine;

    std::atomic<float>* rawValues[mkdub::kNumParams] {};
    float paramValues[mkdub::kNumParams] {};
    std::atomic<int> ccMap[mkdub::kNumParams];
    std::atomic<int> learningParam { -1 };
    std::atomic<int> currentPresetIndex { 0 };
    juce::String currentPresetName { "Jamaican Roots Dub" };
    juce::CriticalSection presetNameLock;

    std::vector<float> monoScratch;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DubMachineAudioProcessor)
};
