#pragma once

// The reverb section: spring tank, dense plate and shimmer.
//
// All three share the same pre-delay buffer and the same stereo output path, so
// switching type reuses memory instead of allocating. The plate is an 8-line
// feedback delay network with a Hadamard mixing matrix (three butterfly stages,
// no multiplications), which is the cheapest way to get a dense, smooth tail.
// Shimmer adds a +12 semitone granular shifter inside the FDN feedback path.

#include "../DelayLine.h"
#include "../Filters.h"
#include "../MkCommon.h"
#include "EffectParams.h"

namespace mkdub
{

class ReverbEngine
{
public:
    void prepare (double sampleRate);
    void reset();

    void process (float* left, float* right, int numSamples, const ReverbParams& params);

    float getEnergy() const noexcept { return energySmoothed; }

private:
    static constexpr int kLines = 8;
    static constexpr int kSprings = 2;
    static constexpr int kDispersion = 6;

    void updateDerived (const ReverbParams& params, int numSamples);
    void processSpring();
    void processPlate (bool shimmer);

    double sr = 48000.0;

    DelayLine preDelayL, preDelayR;
    DelayLine plate[kLines];
    DelayLine springLine[kSprings];
    DelayLine shiftLineL, shiftLineR;

    OnePoleLowpass damp[kLines];
    OnePoleLowpass springDamp[kSprings];
    OnePoleLowpass springHpL, springHpR;
    AllpassFirstOrder springDisp[kSprings][kDispersion];
    AllpassFirstOrder plateDiffL[2], plateDiffR[2];
    AllpassFirstOrder diffusionA, diffusionB;
    float plateLength[kLines] {};
    float plateGain[kLines] {};
    float plateModPhase[kLines] {};
    float plateModInc[kLines] {};
    float plateModOffset[kLines] {};
    double shiftPhaseL = 0.0;

    float springLength[kSprings] {};
    float springFeedback = 0.8f;
    float plateFeedback = 0.85f;
    float shimmerAmount = 0.0f;
    float preDelaySamples = 0.0f;
    float widthMix = 0.8f;
    float modDepth = 0.0f;

    float springStateL = 0.0f, springStateR = 0.0f;
    float sendL = 0.0f, sendR = 0.0f;
    float wetL = 0.0f, wetR = 0.0f;
    int mode = -1;
    float energySmoothed = 0.0f;
};

} // namespace mkdub
