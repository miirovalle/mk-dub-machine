#include "Presets.h"

#include <cstring>

namespace mkdub
{

namespace
{
    using E = PresetEntry;

    // 1 - Jamaican Roots Dub -------------------------------------------------
    const E rootsEntries[] =
    {
        { Param::osc1Wave, 0.42f }, { Param::osc1Level, 0.85f }, { Param::osc1Pw, 0.42f },
        { Param::osc2Wave, 0.30f }, { Param::osc2Level, 0.30f }, { Param::osc2Oct, -1.0f },
        { Param::subLevel, 0.55f }, { Param::subOct, -1.0f },
        { Param::cutoff, 340.0f }, { Param::resonance, 0.36f }, { Param::envAmount, 0.52f },
        { Param::filterEnvD, 0.42f }, { Param::filterEnvS, 0.18f },
        { Param::ampEnvA, 0.004f }, { Param::ampEnvD, 0.9f }, { Param::ampEnvS, 0.6f },
        { Param::ampEnvR, 0.5f },
        { Param::polyphony, 6.0f }, { Param::unisonVoices, 2.0f }, { Param::unisonDetune, 9.0f },
        { Param::echoTime, 375.0f }, { Param::echoFeedback, 0.68f }, { Param::echoSend, 0.42f },
        { Param::echoTone, 0.34f }, { Param::echoDrive, 0.36f }, { Param::tapeAge, 0.42f },
        { Param::wowFlutter, 0.30f }, { Param::echoMode, 0.0f }, { Param::echoHeads, 5.0f },
        { Param::dubDepth, 0.52f },
        { Param::reverbMode, 0.0f }, { Param::reverbSend, 0.18f }, { Param::reverbReturn, 0.45f },
        { Param::reverbSize, 0.55f },
        { Param::dubFilterCutoff, 9000.0f }, { Param::dubFilterReso, 0.18f },
        { Param::dubFilterLfo, 0.25f }, { Param::dubFilterRate, 0.12f },
        { Param::satMix, 0.30f }, { Param::satDrive, 5.0f }, { Param::satType, 0.0f },
        { Param::masterGain, -1.5f }
    };

    // 2 - King Tubby Style Dub ----------------------------------------------
    const E tubbyEntries[] =
    {
        { Param::osc1Wave, 0.48f }, { Param::osc1Level, 0.8f },
        { Param::osc2Wave, 0.22f }, { Param::osc2Level, 0.34f }, { Param::osc2Oct, -1.0f },
        { Param::subLevel, 0.62f },
        { Param::cutoff, 260.0f }, { Param::resonance, 0.52f }, { Param::envAmount, 0.62f },
        { Param::filterEnvD, 0.30f }, { Param::filterEnvS, 0.12f },
        { Param::polyphony, 6.0f },
        { Param::echoTime, 190.0f }, { Param::echoFeedback, 0.76f }, { Param::echoSend, 0.48f },
        { Param::echoTone, 0.28f }, { Param::echoDrive, 0.52f }, { Param::tapeAge, 0.55f },
        { Param::wowFlutter, 0.38f }, { Param::headSpread, 0.85f }, { Param::dubDepth, 0.66f },
        { Param::reverbMode, 0.0f }, { Param::reverbSend, 0.24f }, { Param::reverbReturn, 0.5f },
        { Param::reverbSize, 0.72f },
        { Param::dubFilterCutoff, 5200.0f }, { Param::dubFilterReso, 0.30f },
        { Param::dubFilterLfo, 0.45f }, { Param::dubFilterRate, 0.09f },
        { Param::satMix, 0.38f }, { Param::satDrive, 7.0f },
        { Param::masterGain, -2.0f }
    };

    // 3 - Deep Dub Techno ---------------------------------------------------
    const E technoEntries[] =
    {
        { Param::chordOn, 1.0f }, { Param::chordType, 0.0f }, { Param::chordOctaves, 1.0f },
        { Param::chordStrum, 0.12f }, { Param::chordSpread, 0.55f },
        { Param::osc1Wave, 0.62f }, { Param::osc2Wave, 0.38f }, { Param::osc2Level, 0.42f },
        { Param::subLevel, 0.30f }, { Param::unisonVoices, 3.0f }, { Param::unisonDetune, 16.0f },
        { Param::unisonSpread, 0.75f },
        { Param::cutoff, 720.0f }, { Param::resonance, 0.30f }, { Param::envAmount, 0.25f },
        { Param::filterType, 0.0f },
        { Param::ampEnvA, 0.02f }, { Param::ampEnvD, 1.4f }, { Param::ampEnvS, 0.35f },
        { Param::ampEnvR, 1.6f },
        { Param::echoSync, 1.0f }, { Param::echoDiv, 7.0f }, { Param::echoFeedback, 0.72f },
        { Param::echoSend, 0.34f }, { Param::echoTone, 0.30f }, { Param::dubDepth, 0.55f },
        { Param::echoMode, 2.0f }, { Param::echoWidth, 0.9f },
        { Param::reverbMode, 1.0f }, { Param::reverbSend, 0.30f }, { Param::reverbSize, 0.78f },
        { Param::reverbDamp, 0.55f }, { Param::reverbReturn, 0.55f },
        { Param::stereoWidth, 1.25f }, { Param::bassMono, 0.45f },
        { Param::lfo1Rate, 0.08f }, { Param::modDepthFilter, 0.10f },
        { Param::satMix, 0.28f }, { Param::satDrive, 4.0f },
        { Param::masterGain, -2.5f }
    };

    // 4 - Basic Channel Inspired Atmospheres --------------------------------
    const E basicChannelEntries[] =
    {
        { Param::chordOn, 1.0f }, { Param::chordType, 1.0f }, { Param::chordOctaves, 2.0f },
        { Param::chordStrum, 0.35f }, { Param::chordSpread, 0.85f },
        { Param::osc1Wave, 0.55f }, { Param::osc2Wave, 0.30f }, { Param::osc2Level, 0.35f },
        { Param::unisonVoices, 4.0f }, { Param::unisonDetune, 22.0f }, { Param::drift, 0.35f },
        { Param::cutoff, 900.0f }, { Param::resonance, 0.22f }, { Param::envAmount, 0.15f },
        { Param::ampEnvA, 0.35f }, { Param::ampEnvD, 2.5f }, { Param::ampEnvS, 0.55f },
        { Param::ampEnvR, 3.5f },
        { Param::filterEnvA, 0.5f }, { Param::filterEnvD, 3.0f }, { Param::filterEnvS, 0.4f },
        { Param::echoSync, 1.0f }, { Param::echoDiv, 5.0f }, { Param::echoFeedback, 0.80f },
        { Param::echoSend, 0.30f }, { Param::echoTone, 0.22f }, { Param::dubDepth, 0.62f },
        { Param::tapeAge, 0.55f }, { Param::wowFlutter, 0.30f },
        { Param::reverbMode, 2.0f }, { Param::reverbSend, 0.42f }, { Param::reverbSize, 0.92f },
        { Param::reverbShimmer, 0.45f }, { Param::reverbDamp, 0.35f }, { Param::reverbReturn, 0.62f },
        { Param::reverbPreDelay, 45.0f },
        { Param::stereoWidth, 1.4f }, { Param::bassMono, 0.35f },
        { Param::lfo2Rate, 0.05f }, { Param::modDepthDelay, 0.35f },
        { Param::satMix, 0.30f }, { Param::satDrive, 3.5f },
        { Param::masterGain, -3.0f }
    };

    // 5 - Industrial Dub ----------------------------------------------------
    const E industrialEntries[] =
    {
        { Param::osc1Wave, 0.72f }, { Param::osc2Wave, 0.92f }, { Param::osc2Level, 0.4f },
        { Param::fmAmount, 2.6f }, { Param::fmRatio, 3.0f }, { Param::ringMod, 0.35f },
        { Param::noiseLevel, 0.18f }, { Param::noiseColor, 0.7f },
        { Param::cutoff, 1100.0f }, { Param::resonance, 0.45f }, { Param::filterDrive, 12.0f },
        { Param::filterType, 2.0f }, { Param::envAmount, 0.35f },
        { Param::echoMode, 1.0f }, { Param::echoTime, 260.0f }, { Param::echoFeedback, 0.70f },
        { Param::echoDrive, 0.65f }, { Param::echoTone, 0.30f }, { Param::dubDepth, 0.7f },
        { Param::reverbMode, 1.0f }, { Param::reverbSize, 0.85f }, { Param::reverbSend, 0.28f },
        { Param::crushMix, 0.35f }, { Param::crushBits, 10.0f }, { Param::crushRate, 14000.0f },
        { Param::shiftMix, 0.12f }, { Param::shiftHz, 7.0f },
        { Param::satType, 3.0f }, { Param::satDrive, 12.0f }, { Param::satMix, 0.45f },
        { Param::dubFilterCutoff, 4200.0f }, { Param::dubFilterReso, 0.35f },
        { Param::polyphony, 6.0f }, { Param::masterGain, -4.0f }
    };

    // 6 - Space Echo --------------------------------------------------------
    const E spaceEchoEntries[] =
    {
        { Param::osc1Wave, 0.66f }, { Param::osc1Level, 0.75f },
        { Param::osc2Wave, 0.42f }, { Param::osc2Level, 0.30f }, { Param::osc2Fine, 12.0f },
        { Param::subLevel, 0.25f },
        { Param::cutoff, 1400.0f }, { Param::resonance, 0.24f }, { Param::envAmount, 0.30f },
        { Param::echoMode, 0.0f }, { Param::echoTime, 300.0f }, { Param::echoHeads, 7.0f },
        { Param::headSpread, 0.55f }, { Param::echoFeedback, 0.74f }, { Param::echoSend, 0.55f },
        { Param::echoReturn, 0.82f }, { Param::echoTone, 0.36f }, { Param::tapeAge, 0.60f },
        { Param::wowFlutter, 0.55f }, { Param::echoDrive, 0.40f }, { Param::dubDepth, 0.45f },
        { Param::echoWidth, 0.85f },
        { Param::reverbMode, 0.0f }, { Param::reverbSend, 0.16f }, { Param::reverbSize, 0.5f },
        { Param::reverbReturn, 0.42f },
        { Param::unisonVoices, 3.0f }, { Param::unisonDetune, 11.0f },
        { Param::satMix, 0.35f }, { Param::satDrive, 6.0f }, { Param::tapeAge, 0.6f },
        { Param::masterGain, -6.0f }
    };

    // 7 - Analog Chord Machine ---------------------------------------------
    const E analogChordEntries[] =
    {
        { Param::chordOn, 1.0f }, { Param::chordType, 0.0f }, { Param::chordOctaves, 1.0f },
        { Param::chordStrum, 0.18f }, { Param::chordSpread, 0.7f },
        { Param::osc1Wave, 0.60f }, { Param::osc1Pw, 0.42f }, { Param::osc1Level, 0.8f },
        { Param::osc2Wave, 0.34f }, { Param::osc2Level, 0.42f }, { Param::osc2Fine, 9.0f },
        { Param::unisonVoices, 4.0f }, { Param::unisonDetune, 17.0f }, { Param::drift, 0.28f },
        { Param::cutoff, 1600.0f }, { Param::resonance, 0.26f }, { Param::envAmount, 0.30f },
        { Param::filterEnvA, 0.01f }, { Param::filterEnvD, 0.9f }, { Param::filterEnvS, 0.3f },
        { Param::ampEnvA, 0.008f }, { Param::ampEnvD, 1.2f }, { Param::ampEnvS, 0.7f },
        { Param::ampEnvR, 1.1f },
        { Param::chorusMix, 0.35f }, { Param::chorusRate, 0.28f }, { Param::chorusDepth, 0.5f },
        { Param::echoSync, 1.0f }, { Param::echoDiv, 6.0f }, { Param::echoFeedback, 0.45f },
        { Param::echoSend, 0.22f },
        { Param::reverbMode, 1.0f }, { Param::reverbSend, 0.20f }, { Param::reverbSize, 0.6f },
        { Param::stereoWidth, 1.3f }, { Param::polyphony, 8.0f },
        { Param::satMix, 0.22f }, { Param::satDrive, 3.0f },
        { Param::masterGain, -2.5f }
    };

    // 8 - Deep Sub Bass -----------------------------------------------------
    const E subBassEntries[] =
    {
        { Param::polyMode, 1.0f }, { Param::glideTime, 0.06f },
        { Param::osc1Wave, 0.06f }, { Param::osc1Level, 0.7f },
        { Param::osc2Wave, 0.30f }, { Param::osc2Level, 0.28f }, { Param::osc2Oct, -1.0f },
        { Param::subLevel, 1.0f }, { Param::subOct, -1.0f },
        { Param::cutoff, 180.0f }, { Param::resonance, 0.18f }, { Param::filterDrive, 6.0f },
        { Param::keyTrack, 0.55f }, { Param::envAmount, 0.35f },
        { Param::filterEnvD, 0.35f }, { Param::filterEnvS, 0.15f },
        { Param::ampEnvA, 0.004f }, { Param::ampEnvD, 0.8f }, { Param::ampEnvS, 0.85f },
        { Param::ampEnvR, 0.25f },
        { Param::echoSend, 0.0f }, { Param::reverbSend, 0.0f },
        { Param::stereoWidth, 0.0f }, { Param::bassMono, 1.0f },
        { Param::satMix, 0.25f }, { Param::satType, 1.0f }, { Param::satDrive, 4.0f },
        { Param::masterGain, -1.0f }
    };

    // 9 - Infinite Feedback -------------------------------------------------
    const E infiniteEntries[] =
    {
        { Param::osc1Wave, 0.52f }, { Param::osc2Wave, 0.88f }, { Param::osc2Level, 0.35f },
        { Param::subLevel, 0.4f },
        { Param::cutoff, 600.0f }, { Param::resonance, 0.4f }, { Param::envAmount, 0.4f },
        { Param::echoSync, 1.0f }, { Param::echoDiv, 8.0f }, { Param::echoFeedback, 1.08f },
        { Param::infiniteEcho, 1.0f }, { Param::echoSend, 0.45f }, { Param::echoTone, 0.30f },
        { Param::echoDrive, 0.55f }, { Param::dubDepth, 0.85f }, { Param::tapeAge, 0.5f },
        { Param::wowFlutter, 0.35f },
        { Param::reverbMode, 2.0f }, { Param::reverbSend, 0.35f }, { Param::reverbSize, 0.95f },
        { Param::reverbShimmer, 0.6f }, { Param::reverbReturn, 0.5f },
        { Param::lfo2Rate, 0.04f }, { Param::modDepthDelay, 0.45f },
        { Param::lfo1Rate, 0.06f }, { Param::modDepthFilter, 0.25f },
        { Param::satMix, 0.35f }, { Param::satDrive, 6.0f },
        { Param::masterGain, -10.0f }
    };

    // 10 - Psychedelic Dub -------------------------------------------------
    const E psychedelicEntries[] =
    {
        { Param::osc1Wave, 0.58f }, { Param::osc2Wave, 0.80f }, { Param::osc2Level, 0.35f },
        { Param::fmAmount, 1.2f }, { Param::fmRatio, 1.5f }, { Param::ringMod, 0.15f },
        { Param::unisonVoices, 5.0f }, { Param::unisonDetune, 26.0f }, { Param::drift, 0.5f },
        { Param::cutoff, 950.0f }, { Param::resonance, 0.48f }, { Param::envAmount, 0.45f },
        { Param::filterType, 4.0f },
        { Param::phaserMix, 0.42f }, { Param::phaserRate, 0.12f }, { Param::phaserFeedback, 0.62f },
        { Param::flangerMix, 0.28f }, { Param::flangerRate, 0.09f }, { Param::flangerFeedback, 0.55f },
        { Param::shiftMix, 0.30f }, { Param::shiftHz, 2.5f },
        { Param::echoSync, 1.0f }, { Param::echoDiv, 6.0f }, { Param::echoFeedback, 0.88f },
        { Param::echoSend, 0.5f }, { Param::dubDepth, 0.9f }, { Param::echoMode, 3.0f },
        { Param::reverbMode, 2.0f }, { Param::reverbSize, 0.9f }, { Param::reverbShimmer, 0.7f },
        { Param::reverbSend, 0.4f },
        { Param::randomAmount, 0.35f }, { Param::randomRate, 0.8f },
        { Param::lfo3Shape, 5.0f }, { Param::lfo3Rate, 0.3f }, { Param::modDepthAmp, 0.15f },
        { Param::satMix, 0.3f }, { Param::satType, 1.0f }, { Param::satDrive, 5.0f },
        { Param::crushMix, 0.12f }, { Param::crushBits, 12.0f },
        { Param::masterGain, -4.5f }
    };

    template <typename T, int N>
    constexpr int countOf (const T (&)[N]) { return N; }

    const FactoryPreset kPresets[] =
    {
        { "Jamaican Roots Dub", "Dub", "Deep sub, slow tape echo, spring tank",
          rootsEntries, countOf (rootsEntries) },
        { "King Tubby Style Dub", "Dub", "Short dark tape slap, screaming console filter",
          tubbyEntries, countOf (tubbyEntries) },
        { "Deep Dub Techno", "Dub Techno", "Tempo-locked triad stabs, ping-pong, plate",
          technoEntries, countOf (technoEntries) },
        { "Basic Channel Atmosphere", "Atmosphere", "Endless shimmer chords, breathing delay",
          basicChannelEntries, countOf (basicChannelEntries) },
        { "Industrial Dub", "Experimental", "FM metal, BBD smear, bit crush",
          industrialEntries, countOf (industrialEntries) },
        { "Space Echo", "Dub", "Three heads, worn tape, wow and flutter",
          spaceEchoEntries, countOf (spaceEchoEntries) },
        { "Analog Chord Machine", "Synth", "Wide detuned chord stabs with chorus",
          analogChordEntries, countOf (analogChordEntries) },
        { "Deep Sub Bass", "Bass", "Mono, glided, pure low end",
          subBassEntries, countOf (subBassEntries) },
        { "Infinite Feedback", "Experimental", "Self-oscillating echo wash",
          infiniteEntries, countOf (infiniteEntries) },
        { "Psychedelic Dub", "Experimental", "Phased, shifted, shimmering chaos",
          psychedelicEntries, countOf (psychedelicEntries) }
    };
} // namespace

int getNumFactoryPresets()
{
    return countOf (kPresets);
}

const FactoryPreset& getFactoryPreset (int index)
{
    return kPresets[clampi (index, 0, getNumFactoryPresets() - 1)];
}

int findFactoryPreset (const char* name)
{
    if (name == nullptr)
        return -1;

    for (int i = 0; i < getNumFactoryPresets(); ++i)
        if (std::strcmp (kPresets[i].name, name) == 0)
            return i;

    return -1;
}

void applyFactoryPreset (int index, float* dest)
{
    for (int i = 0; i < kNumParams; ++i)
        dest[i] = paramInfo (i).defaultValue;

    const FactoryPreset& preset = getFactoryPreset (index);

    for (int i = 0; i < preset.count; ++i)
    {
        const PresetEntry& e = preset.entries[i];
        const auto& info = paramInfo (e.param);
        dest[(int) e.param] = clampf (e.value, info.minValue, info.maxValue);
    }
}

} // namespace mkdub
