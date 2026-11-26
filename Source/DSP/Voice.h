#pragma once

// A single synthesizer voice.
//
// Per voice: up to 8 unison oscillator pairs (band-limited wavetable + FM
// partner) + sub sine + noise + optional ring modulation, one 4-pole
// zero-delay-feedback ladder filter, one VCA.
//
// iPad A10X budget notes:
//  * One ladder per voice instead of one per channel. Unison panning is carried
//    in the side signal and reconstructed after the filter, so the stereo image
//    survives at half the filter cost. The side path is low-passed in step with
//    the cutoff so wide unison never sounds brighter than the filtered core.
//  * The filter cutoff is only recalculated when the filter envelope has moved
//    by a meaningful amount, which removes a tan() per sample per voice.
//  * Table pointers and phase increments are resolved once per control chunk,
//    not per sample.

#include "Envelope.h"
#include "Filters.h"
#include "MkCommon.h"
#include "Params.h"
#include "Wavetable.h"

namespace mkdub
{

struct VoiceSettings
{
    double masterTune = 440.0;
    float pitchBendSemis = 0.0f;
    float pitchMod1Semis = 0.0f;
    float pitchMod2Semis = 0.0f;
    float glideTime = 0.0f;

    float osc1Wave = 0.34f, osc1Level = 0.80f, osc1Pw = 0.5f;
    int   osc1Oct = 0, osc1Semi = 0;
    float osc1Fine = 0.0f;

    float osc2Wave = 0.55f, osc2Level = 0.32f;
    int   osc2Oct = -1, osc2Semi = 0;
    float osc2Fine = 7.0f;

    float fmAmount = 0.0f, fmRatio = 1.0f;
    float subLevel = 0.35f;
    int   subOct = -1;
    float noiseLevel = 0.0f, noiseColor = 0.45f;
    float ringMod = 0.0f;

    int   unisonVoices = 1;
    float unisonDetune = 14.0f, unisonSpread = 0.55f, drift = 0.16f;

    float cutoff = 620.0f, resonance = 0.24f, filterDrive = 4.0f;
    int   filterType = 0;
    float keyTrack = 0.4f, envAmount = 0.38f;
    float cutoffModOct = 0.0f;
    float resonanceMod = 0.0f;
    float driveMod = 0.0f;

    float fAttack = 0.005f, fDecay = 0.55f, fSustain = 0.30f, fRelease = 0.60f;
    float aAttack = 0.008f, aDecay = 0.70f, aSustain = 0.78f, aRelease = 0.95f;

    float velSens = 0.55f;
    float panL = 0.7071f, panR = 0.7071f;
    float gainTrim = 1.0f;
};

class Voice
{
public:
    static constexpr int kMaxUnison = 8;

    void prepare (double sampleRate, const WaveBank* bank);
    void reset();

    void startNote (int midiNote, float vel, bool retrigger, const VoiceSettings& settings,
                    uint32_t seed, double startNoteOffset = 0.0);
    void steerToNote (int midiNote, bool retrigger, const VoiceSettings& settings);
    void stopNote();
    void quickFade (float seconds);
    void kill();

    void renderAdd (float* left, float* right, int numSamples, const VoiceSettings& settings);

    bool isActive() const noexcept { return ampEnv.isActive(); }
    bool isReleasing() const noexcept { return ampEnv.isReleasing(); }
    int getNote() const noexcept { return note; }
    float getVelocity() const noexcept { return velocity; }
    float getEnvLevel() const noexcept { return ampEnv.getLevel(); }
    uint32_t getStartOrder() const noexcept { return startOrder; }
    void setStartOrder (uint32_t order) noexcept { startOrder = order; }

private:
    struct UnisonOsc
    {
        double phase1 = 0.0;
        double phase2 = 0.0;
        double subPhase = 0.0;
        float centOffset = 0.0f;
        float driftState = 0.0f;
        float inc1 = 0.0f, inc2 = 0.0f, incSub = 0.0f;
        float panL = 0.7071f, panR = 0.7071f;
    };

    void updateBlock (const VoiceSettings& settings, int numSamples);
    void updateFilter (float envValue, const VoiceSettings& settings);
    float noteToHz (double midiNoteValue, double tune) const noexcept;

    double sr = 48000.0;
    const WaveBank* waveBank = nullptr;

    UnisonOsc oscs[kMaxUnison];
    int unisonCount = 1;
    float unisonNorm = 1.0f;

    LadderFilter filter;
    OnePoleLowpass sideFilter;
    AdsrEnvelope filterEnv, ampEnv;

    OnePoleLowpass noiseTilt;
    Rng noiseRng { 0x1234567u };
    Rng driftRng { 0x89abcdefu };

    WaveBank::Morph morph1, morph2;
    const float* sineTable = nullptr;
    int sineSize = 64;
    float pulseWidth1 = 0.5f;
    float level1 = 0.8f, level2 = 0.32f, levelSub = 0.35f;
    float ringAmount = 0.0f;
    float fmIndex = 0.0f;
    float noiseLevel = 0.0f;
    float ampGain = 0.33f;
    float glideCoeff = 1.0f;

    int note = 60;
    float velocity = 0.8f;
    double glideNote = 60.0;
    double targetNote = 60.0;
    uint32_t startOrder = 0;

    float lastFilterEnv = -1.0f;
    int filterCountdown = 0;
    float noiseState = 0.0f;
};

} // namespace mkdub
