#include "PluginProcessor.h"

#include "PluginEditor.h"

namespace
{
    juce::String groupName (mkdub::ParamGroup group)
    {
        switch (group)
        {
            case mkdub::ParamGroup::oscillator:     return "Oscillator";
            case mkdub::ParamGroup::filterEnvelope: return "Filter and Envelopes";
            case mkdub::ParamGroup::voiceChord:     return "Voice and Chord";
            case mkdub::ParamGroup::echo:           return "Dub Echo";
            case mkdub::ParamGroup::reverb:         return "Reverb";
            case mkdub::ParamGroup::modFx:          return "Modulation FX";
            case mkdub::ParamGroup::colour:         return "Colour";
            case mkdub::ParamGroup::master:         return "Master";
            case mkdub::ParamGroup::modulation:     return "Modulation";
            case mkdub::ParamGroup::matrix:         return "Mod Matrix";
            default:                                return "Other";
        }
    }

    juce::String formatValue (int paramIndex, float value)
    {
        return juce::String (mkdub::formatParamValue ((mkdub::Param) paramIndex, value));
    }
} // namespace

// ---------------------------------------------------------------------------
// Parameter layout
// ---------------------------------------------------------------------------

juce::AudioProcessorValueTreeState::ParameterLayout DubMachineAudioProcessor::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    for (int i = 0; i < mkdub::kNumParams; ++i)
    {
        const auto& info = mkdub::paramInfo (i);
        const auto paramId = juce::ParameterID { info.id, 1 };
        const int options = mkdub::numOptions ((mkdub::Param) i);

        if (options > 0)
        {
            juce::StringArray choices;

            for (int o = 0; o < options; ++o)
                choices.add (juce::String (mkdub::optionName ((mkdub::Param) i, o)));

            layout.add (std::make_unique<juce::AudioParameterChoice> (
                paramId, info.name, choices,
                juce::jlimit (0, options - 1, (int) std::lround (info.defaultValue)),
                juce::AudioParameterChoiceAttributes().withLabel (info.suffix)));
        }
        else
        {
            juce::NormalisableRange<float> range (info.minValue, info.maxValue, info.interval(),
                                                  info.skew);

            layout.add (std::make_unique<juce::AudioParameterFloat> (
                paramId, info.name, range, info.defaultValue,
                juce::AudioParameterFloatAttributes()
                    .withLabel (info.suffix)
                    .withStringFromValueFunction ([i] (float v, int) { return formatValue (i, v); })));
        }
    }

    return layout;
}

// ---------------------------------------------------------------------------
// Construction and lifecycle
// ---------------------------------------------------------------------------

DubMachineAudioProcessor::DubMachineAudioProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "MKDUB", createParameterLayout())
{
    for (int i = 0; i < mkdub::kNumParams; ++i)
    {
        rawValues[i] = apvts.getRawParameterValue (mkdub::paramInfo (i).id);
        ccMap[i].store (-1);
        paramValues[i] = mkdub::paramInfo (i).defaultValue;
    }

    engine.prepare (44100.0, 512);

    // Start on a musically complete patch rather than raw defaults.
    loadFactoryPreset (0);
}

DubMachineAudioProcessor::~DubMachineAudioProcessor() = default;

void DubMachineAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.prepare (sampleRate, samplesPerBlock);
    monoScratch.assign ((size_t) std::max (1, samplesPerBlock), 0.0f);
    updateParameterCache();
}

void DubMachineAudioProcessor::releaseResources()
{
    engine.reset();
}

bool DubMachineAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    if (layouts.getMainInputChannelSet() != juce::AudioChannelSet::disabled())
        return false;

    const auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
}

void DubMachineAudioProcessor::updateParameterCache()
{
    for (int i = 0; i < mkdub::kNumParams; ++i)
        paramValues[i] = rawValues[i] != nullptr ? rawValues[i]->load() : mkdub::paramInfo (i).defaultValue;
}

void DubMachineAudioProcessor::writeParameterFromMidi (int paramIndex, float normalised)
{
    const auto& info = mkdub::paramInfo (paramIndex);
    float value = info.minValue + (info.maxValue - info.minValue) * juce::jlimit (0.0f, 1.0f, normalised);

    if (info.steps > 0)
        value = info.minValue + std::round ((value - info.minValue) / info.interval()) * info.interval();

    value = juce::jlimit (info.minValue, info.maxValue, value);

    // Written straight into the parameter's atomic: realtime safe, and the
    // editor reads raw values on its timer so the UI still follows.
    if (rawValues[paramIndex] != nullptr)
        rawValues[paramIndex]->store (value);
}

void DubMachineAudioProcessor::applyMidiMessage (const juce::MidiMessage& message)
{
    if (message.isNoteOn())
    {
        engine.noteOn (message.getNoteNumber(), message.getFloatVelocity(), paramValues);
    }
    else if (message.isNoteOff())
    {
        engine.noteOff (message.getNoteNumber(), paramValues);
    }
    else if (message.isAllNotesOff() || message.isAllSoundOff())
    {
        engine.allNotesOff (paramValues);
    }
    else if (message.isPitchWheel())
    {
        engine.setPitchBend (juce::jlimit (-1.0f, 1.0f,
            (message.getPitchWheelValue() - 8192) / 8192.0f));
    }
    else if (message.isChannelPressure())
    {
        engine.setAftertouch (message.getChannelPressureValue() / 127.0f);
    }
    else if (message.isController())
    {
        const int cc = message.getControllerNumber();
        const float value = (float) message.getControllerValue() / 127.0f;

        if (cc == 1)
            engine.setModWheel (value);
        else if (cc == 64)
            engine.setSustainPedal (value > 0.5f, paramValues);

        const int learning = learningParam.load();

        if (learning >= 0)
        {
            ccMap[learning].store (cc);
            learningParam.store (-1);
        }

        for (int i = 0; i < mkdub::kNumParams; ++i)
            if (ccMap[i].load() == cc)
            {
                writeParameterFromMidi (i, value);
                midiActivity.fetch_add (1);
            }
    }
}

void DubMachineAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();

    keyboardState.processNextMidiBuffer (midi, 0, numSamples, true);

    if (auto* hostPlayHead = getPlayHead())
    {
        if (auto position = hostPlayHead->getPosition())
        {
            if (auto bpm = position->getBpm())
                engine.setTempo (*bpm);
        }
    }

    // Read the parameters before the MIDI, so a note started in this block uses
    // the automation values the host sent for this block.
    updateParameterCache();

    for (const auto metadata : midi)
        applyMidiMessage (metadata.getMessage());

    updateParameterCache();

    float* left = buffer.getWritePointer (0);

    if (numChannels > 1)
    {
        float* right = buffer.getWritePointer (1);
        engine.process (left, right, numSamples, paramValues);
    }
    else
    {
        if ((int) monoScratch.size() < numSamples)
            monoScratch.assign ((size_t) numSamples, 0.0f);

        engine.process (left, monoScratch.data(), numSamples, paramValues);

        for (int i = 0; i < numSamples; ++i)
            left[i] = 0.5f * (left[i] + monoScratch[(size_t) i]);
    }

    for (int ch = 2; ch < numChannels; ++ch)
        buffer.clear (ch, 0, numSamples);
}

// ---------------------------------------------------------------------------
// Programs
// ---------------------------------------------------------------------------

int DubMachineAudioProcessor::getNumPrograms()
{
    return juce::jmax (1, mkdub::getNumFactoryPresets());
}

int DubMachineAudioProcessor::getCurrentProgram()
{
    return getCurrentPresetIndex();
}

void DubMachineAudioProcessor::setCurrentProgram (int index)
{
    loadFactoryPreset (index);
}

const juce::String DubMachineAudioProcessor::getProgramName (int index)
{
    if (index >= 0 && index < mkdub::getNumFactoryPresets())
        return mkdub::getFactoryPreset (index).name;

    return {};
}

void DubMachineAudioProcessor::changeProgramName (int, const juce::String&)
{
    // Factory presets are read-only; user presets live in files.
}

// ---------------------------------------------------------------------------
// Presets
// ---------------------------------------------------------------------------

void DubMachineAudioProcessor::loadFactoryPreset (int index)
{
    mkdub::applyFactoryPreset (index, paramValues);

    for (int i = 0; i < mkdub::kNumParams; ++i)
    {
        if (auto* param = dynamic_cast<juce::RangedAudioParameter*> (apvts.getParameter (mkdub::paramInfo (i).id)))
            param->setValueNotifyingHost (param->convertTo0to1 (paramValues[i]));
    }

    const int clampedIndex = juce::jlimit (0, mkdub::getNumFactoryPresets() - 1, index);
    currentPresetIndex.store (clampedIndex);

    {
        const juce::ScopedLock lock (presetNameLock);
        currentPresetName = juce::String (mkdub::getFactoryPreset (clampedIndex).name);
    }

    updateParameterCache();
}

juce::String DubMachineAudioProcessor::getPresetName() const
{
    const juce::ScopedLock lock (presetNameLock);
    return currentPresetName;
}

juce::StringArray DubMachineAudioProcessor::getFactoryPresetNames() const
{
    juce::StringArray names;

    for (int i = 0; i < mkdub::getNumFactoryPresets(); ++i)
        names.add (mkdub::getFactoryPreset (i).name);

    return names;
}

juce::File DubMachineAudioProcessor::getUserPresetDirectory()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
             .getChildFile ("MKDubMachine")
             .getChildFile ("Presets");
}

void DubMachineAudioProcessor::collectValues (float* dest) const
{
    for (int i = 0; i < mkdub::kNumParams; ++i)
        dest[i] = rawValues[i] != nullptr ? rawValues[i]->load() : mkdub::paramInfo (i).defaultValue;
}

bool DubMachineAudioProcessor::savePresetToFile (const juce::File& file)
{
    juce::ValueTree tree ("MKDubPreset");
    tree.setProperty ("name", getPresetName(), nullptr);
    tree.setProperty ("format", 1, nullptr);

    float current[mkdub::kNumParams] {};
    collectValues (current);

    for (int i = 0; i < mkdub::kNumParams; ++i)
        tree.setProperty (mkdub::paramInfo (i).id, current[i], nullptr);

    auto xml = tree.createXml();

    if (xml == nullptr)
        return false;

    file.getParentDirectory().createDirectory();
    return xml->writeTo (file);
}

bool DubMachineAudioProcessor::loadPresetFromFile (const juce::File& file)
{
    if (! file.existsAsFile())
        return false;

    auto xml = juce::XmlDocument::parse (file);

    if (xml == nullptr)
        return false;

    auto tree = juce::ValueTree::fromXml (*xml);

    if (! tree.isValid() || ! tree.hasType ("MKDubPreset"))
        return false;

    for (int i = 0; i < mkdub::kNumParams; ++i)
    {
        const auto& info = mkdub::paramInfo (i);

        if (! tree.hasProperty (info.id))
            continue;

        const float value = (float) (double) tree.getProperty (info.id);

        if (auto* param = dynamic_cast<juce::RangedAudioParameter*> (apvts.getParameter (info.id)))
            param->setValueNotifyingHost (param->convertTo0to1 (juce::jlimit (info.minValue, info.maxValue, value)));
    }

    {
        const juce::ScopedLock lock (presetNameLock);
        currentPresetName = tree.getProperty ("name", "User Preset").toString();
    }

    currentPresetIndex.store (-1);
    updateParameterCache();
    return true;
}

// ---------------------------------------------------------------------------
// MIDI learn
// ---------------------------------------------------------------------------

void DubMachineAudioProcessor::beginMidiLearn (int paramIndex)
{
    if (paramIndex >= 0 && paramIndex < mkdub::kNumParams)
        learningParam.store (paramIndex);
}

void DubMachineAudioProcessor::endMidiLearn()
{
    learningParam.store (-1);
}

bool DubMachineAudioProcessor::isLearning (int paramIndex) const noexcept
{
    return learningParam.load() == paramIndex;
}

int DubMachineAudioProcessor::getMappedCc (int paramIndex) const noexcept
{
    if (paramIndex < 0 || paramIndex >= mkdub::kNumParams)
        return -1;

    return ccMap[paramIndex].load();
}

void DubMachineAudioProcessor::clearMidiMapping (int paramIndex)
{
    if (paramIndex >= 0 && paramIndex < mkdub::kNumParams)
        ccMap[paramIndex].store (-1);
}

juce::String DubMachineAudioProcessor::getMidiLearnStatus() const
{
    for (int i = 0; i < mkdub::kNumParams; ++i)
        if (isLearning (i))
            return "Move a MIDI controller for: " + juce::String (mkdub::paramInfo (i).name);

    return {};
}

void DubMachineAudioProcessor::addMidiMapToState (juce::ValueTree& tree)
{
    juce::ValueTree map ("MidiMap");

    for (int i = 0; i < mkdub::kNumParams; ++i)
    {
        const int cc = ccMap[i].load();

        if (cc >= 0)
            map.setProperty (mkdub::paramInfo (i).id, cc, nullptr);
    }

    tree.appendChild (map, nullptr);
}

void DubMachineAudioProcessor::restoreMidiMap (const juce::ValueTree& tree)
{
    for (int i = 0; i < mkdub::kNumParams; ++i)
    {
        const auto& info = mkdub::paramInfo (i);

        if (tree.hasProperty (info.id))
            ccMap[i].store ((int) tree.getProperty (info.id));
        else
            ccMap[i].store (-1);
    }
}

// ---------------------------------------------------------------------------
// State
// ---------------------------------------------------------------------------

void DubMachineAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto tree = apvts.copyState();

    tree.setProperty ("presetName", getPresetName(), nullptr);
    tree.setProperty ("presetIndex", getCurrentPresetIndex(), nullptr);
    tree.setProperty ("editorWidth", editorWidth, nullptr);
    tree.setProperty ("editorHeight", editorHeight, nullptr);

    addMidiMapToState (tree);

    if (auto xml = tree.createXml())
        copyXmlToBinary (*xml, destData);
}

void DubMachineAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary (data, sizeInBytes);

    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
        return;

    auto tree = juce::ValueTree::fromXml (*xml);

    if (! tree.isValid())
        return;

    apvts.replaceState (tree);

    editorWidth = juce::jlimit (900, 2400, (int) tree.getProperty ("editorWidth", 1280));
    editorHeight = juce::jlimit (600, 1600, (int) tree.getProperty ("editorHeight", 800));

    currentPresetIndex.store ((int) tree.getProperty ("presetIndex", -1));

    {
        const juce::ScopedLock lock (presetNameLock);
        currentPresetName = tree.getProperty ("presetName", "User Patch").toString();
    }

    if (auto map = tree.getChildWithName ("MidiMap"); map.isValid())
        restoreMidiMap (map);

    updateParameterCache();
}

juce::AudioProcessorEditor* DubMachineAudioProcessor::createEditor()
{
    return new DubMachineAudioProcessorEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new DubMachineAudioProcessor();
}
