#pragma once

// Colour and master stages.
//
//   Saturation   - four circuits (tape / tube / transistor / fuzz), 2x
//                  oversampled when the user enables HQ mode
//   BitCrusher   - bit depth plus sample rate reduction
//   FreqShifter  - quadrature Hilbert shifter for the classic dub ring-mod wash
//   StereoWidth  - mid/side width with optional bass mono
//   DubFilter    - the console filter: resonant LP/HP/BP across the whole mix
//   Limiter      - peak limiter plus final safety clip

#include "../DelayLine.h"
#include "../Filters.h"
#include "../MkCommon.h"
#include "EffectParams.h"

#include <vector>

namespace mkdub
{

class ColourEngine
{
public:
    void prepare (double sampleRate, int maxBlock);
    void reset();

    void process (float* left, float* right, int numSamples, const ColourParams& params, bool hqOversample);

private:
    void processSaturation (float* left, float* right, int numSamples, const ColourParams& params,
                            bool hqOversample);

    double sr = 48000.0;
    int maxBlockSize = 0;

    // Saturation
    AdaaTanh satL, satR;
    OnePoleLowpass tapeToneL, tapeToneR;
    DcBlocker dcL, dcR;
    float satDriveGain = 1.0f, satComp = 1.0f;
    int satType = 0;
    float satMix = 0.0f;

    // 2x oversampling scratch
    std::vector<float> overL, overR, downL, downR;
    Oversampler2x oversamplerL, oversamplerR;
    bool oversamplerReady = false;

    // Bit crusher
    float crushHoldL = 0.0f, crushHoldR = 0.0f;
    int crushCounter = 0;
    float crushStep = 1.0f;
    int crushPeriod = 1;
    float crushMix = 0.0f;

    // Frequency shifter
    AllpassFirstOrder hilbertAL_L[4], hilbertAQ_L[4];
    AllpassFirstOrder hilbertAL_R[4], hilbertAQ_R[4];
    double shiftPhase = 0.0;
    float shiftMix = 0.0f;
    float shiftCos = 1.0f, shiftSin = 0.0f;

    // Stereo width
    float widthValue = 1.0f, bassMonoValue = 0.0f;
    OnePoleLowpass sideBassL, sideBassR;
};

class DubFilterStage
{
public:
    void prepare (double sampleRate);
    void reset();
    void process (float* left, float* right, int numSamples,
                  int mode, float cutoffHz, float resonance, float sweepAmount, float sweepRate);

private:
    double sr = 48000.0;
    TptSvf filterL, filterR;
    double lfoPhase = 0.0;
};

class MasterLimiter
{
public:
    void prepare (double sampleRate);
    void reset();
    void process (float* left, float* right, int numSamples, float gainDb, bool enabled);

    float getPeak() const noexcept { return peakSmoothed; }
    float getPeakL() const noexcept { return peakL; }
    float getPeakR() const noexcept { return peakR; }
    float getGainReduction() const noexcept { return 1.0f - gainReductionSmoothed; }

private:
    double sr = 48000.0;
    float gainEnvelope = 1.0f;
    float attackCoeff = 0.5f, releaseCoeff = 0.0005f;
    float peakSmoothed = 0.0f;
    float peakL = 0.0f, peakR = 0.0f;
    float gainReductionSmoothed = 1.0f;
};

} // namespace mkdub
