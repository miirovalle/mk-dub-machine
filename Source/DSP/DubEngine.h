#pragma once

// Top level of the audio engine: parameter mapping, modulation, signal flow and
// telemetry. This is the only class the plugin wrapper talks to.
//
// Signal flow
//   voices -> tremolo/pan -> kill switch -> mod FX -> dub echo -> reverb
//          -> saturation -> bit crush -> frequency shift -> width
//          -> console filter -> limiter
//
// Everything runs in fixed 32-sample control chunks: parameter mapping,
// modulation and effect coefficient updates happen once per chunk while the
// audio loops stay branch-simple and cache friendly.

#include "Effects/ColourStages.h"
#include "Effects/EffectParams.h"
#include "Effects/EchoEngine.h"
#include "Effects/ModFx.h"
#include "Effects/ReverbEngine.h"
#include "Envelope.h"
#include "Lfo.h"
#include "Params.h"
#include "SynthEngine.h"
#include "Wavetable.h"

#include <atomic>
#include <vector>

namespace mkdub
{

class DubEngine
{
public:
    static constexpr int kScopeSize = 1024;

    void prepare (double sampleRate, int maxBlockSize);
    void reset();

    void setTempo (double bpm) noexcept;
    void noteOn (int midiNote, float velocity, const float* parameterValues);
    void noteOff (int midiNote, const float* parameterValues);
    void allNotesOff (const float* parameterValues);
    void setSustainPedal (bool down, const float* parameterValues);

    // Convenience overloads using the values from the last process() call.
    void noteOn (int midiNote, float velocity) { noteOn (midiNote, velocity, values); }
    void noteOff (int midiNote) { noteOff (midiNote, values); }
    void allNotesOff() { allNotesOff (values); }
    void setSustainPedal (bool down) { setSustainPedal (down, values); }
    void setPitchBend (float normalised) noexcept;
    void setModWheel (float value) noexcept;
    void setAftertouch (float value) noexcept;

    void process (float* left, float* right, int numSamples, const float* parameterValues);

    // ---- telemetry for the editor -------------------------------------
    float getSynthLevel() const noexcept { return synthLevel.load (std::memory_order_relaxed); }
    float getEchoEnergy() const noexcept { return echoEnergy.load (std::memory_order_relaxed); }
    float getReverbEnergy() const noexcept { return reverbEnergy.load (std::memory_order_relaxed); }
    float getMasterPeak() const noexcept { return masterPeak.load (std::memory_order_relaxed); }
    float getPeakL() const noexcept { return peakL.load (std::memory_order_relaxed); }
    float getPeakR() const noexcept { return peakR.load (std::memory_order_relaxed); }
    float getGainReduction() const noexcept { return gainReduction.load (std::memory_order_relaxed); }
    int getActiveVoices() const noexcept { return activeVoices.load (std::memory_order_relaxed); }
    float getFeedbackValue() const noexcept { return echo.getFeedbackAmount(); }
    float getHeadTime (int index) const noexcept { return echo.getHeadTimeSeconds (index); }
    float getLfoValue (int index) const noexcept;
    float getEnvFollow() const noexcept { return envValue.load (std::memory_order_relaxed); }
    float getFilterLfo() const noexcept { return filterLfoPhase.load (std::memory_order_relaxed); }
    int copyScope (float* dest, int maxSamples) const noexcept;

private:
    void updateModulation (const float* v, int numSamples);
    void updateParams (const float* v, int numSamples);
    float sourceValue (int sourceIndex) const noexcept;
    void cacheValues (const float* v);

    double sr = 48000.0;
    int maxBlock = 512;
    double tempo = 120.0;
    bool sustainDown = false;

    WaveBank waveBank;
    SynthEngine synth;
    EchoEngine echo;
    ReverbEngine reverb;
    ModFxEngine modFx;
    ColourEngine colour;
    DubFilterStage dubFilter;
    MasterLimiter limiter;

    Lfo lfo1, lfo2, lfo3, randomLfo;
    EnvelopeFollower envFollower;

    // Parameter smoothing: gains and sends are interpolated so host automation
    // and UI gestures never step.
    OnePoleSmoother gainSmoother, echoSendSmoother, echoReturnSmoother;
    OnePoleSmoother reverbSendSmoother, reverbReturnSmoother;
    OnePoleSmoother dubCutSmoother, dubResSmoother;

    // Final DC guard: whatever the effect chain does, sub-sonic offset never
    // reaches the host.
    DcBlocker outputDcL, outputDcR;

    SynthParams synthParams;
    EchoParams echoParams;
    ReverbParams reverbParams;
    ModFxParams modFxParams;
    ColourParams colourParams;
    MasterParams masterParams;

    float values[kNumParams] {};

    float bendNormalised = 0.0f;
    float modWheelValue = 0.0f;
    float aftertouchValue = 0.0f;
    int lastNote = 60;
    float lastVelocity = 0.8f;

    // modulation destination sums, refreshed per chunk
    float dstCutoffOct = 0.0f, dstResonance = 0.0f, dstPitch1 = 0.0f, dstPitch2 = 0.0f;
    float dstFm = 0.0f, dstLevel1 = 0.0f, dstLevel2 = 0.0f, dstPw = 0.0f;
    float dstAmp = 0.0f, dstPan = 0.0f, dstEchoTime = 0.0f, dstEchoFb = 0.0f;
    float dstEchoTone = 0.0f, dstReverb = 0.0f, dstPhaserRate = 0.0f, dstWidth = 0.0f;
    float dstDrive = 0.0f;

    float killGain = 1.0f;

    std::vector<float> scopeBuffer;
    std::atomic<uint32_t> scopeWrite { 0 };

    std::atomic<float> synthLevel { 0.0f }, echoEnergy { 0.0f }, reverbEnergy { 0.0f };
    std::atomic<float> masterPeak { 0.0f }, gainReduction { 1.0f }, envValue { 0.0f };
    std::atomic<float> peakL { 0.0f }, peakR { 0.0f };
    std::atomic<float> filterLfoPhase { 0.0f };
    std::atomic<int> activeVoices { 0 };
};

} // namespace mkdub
