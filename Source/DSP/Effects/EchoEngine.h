#pragma once

// The dub echo machine.
//
// Four machines share one pair of stereo delay lines:
//   Tape      - three virtual heads with wow/flutter, per-repeat HF loss and
//               tape compression (Roland Space Echo behaviour)
//   BBD       - bucket brigade: companding pre/de-emphasis, clock jitter and a
//               dark, soft feedback path
//   Ping Pong - cross-fed stereo repeats
//   Hybrid    - tape heads plus a short BBD tap, the classic dub "double slap"
//
// All four feed the dub feedback network: resonant loop filter, drive stage and
// the Infinite / Freeze controls that keep the loop circulating without input.

#include "../DelayLine.h"
#include "../Filters.h"
#include "../MkCommon.h"
#include "EffectParams.h"

namespace mkdub
{

class EchoEngine
{
public:
    void prepare (double sampleRate, float maxDelaySeconds = 2.4f);
    void reset();

    void process (float* left, float* right, int numSamples, const EchoParams& params);

    // UI telemetry.
    float getEnergy() const noexcept { return energySmoothed; }
    float getHeadTimeSeconds (int head) const noexcept { return headTimes[clampi (head, 0, 2)]; }
    float getFeedbackAmount() const noexcept { return feedbackSmoothed; }

private:
    void updateDerived (const EchoParams& params);

    double sr = 48000.0;
    float maxDelaySamples = 48000.0f;

    DelayLine lineL, lineR;
    DelayLine shortL, shortR; // BBD tap for the hybrid machine

    TptSvf loopFilterL, loopFilterR;
    OnePoleLowpass toneL, toneR;
    OnePoleLowpass ageL, ageR;
    OnePoleLowpass preL, preR, postL, postR;

    // A high-pass inside the loop: without it a unity-gain feedback loop with a
    // saturator can settle on a DC fixed point instead of oscillating musically.
    DcBlocker dcL, dcR;

    double wowPhase = 0.0, flutterPhase = 0.0, jitterPhase = 0.0, filterLfoPhase = 0.0;
    double wowInc = 0.0, flutterInc = 0.0, jitterInc = 0.0, filterLfoInc = 0.0;

    float delaySamples = 18000.0f;
    float feedbackGain = 0.62f;
    float toneCutoff = 6000.0f;
    float ageCutoff = 9000.0f;
    float driveGain = 1.0f;
    float driveComp = 1.0f;
    float modDepthSamples = 0.0f;
    float headTimes[3] { 0.15f, 0.3f, 0.45f };
    float headSamples[3] { 7200.0f, 14400.0f, 21600.0f };
    float headGains[3] { 1.0f, 1.0f, 1.0f };
    float headPanL[3] { 0.5f, 0.707f, 0.95f };
    float headPanR[3] { 0.95f, 0.707f, 0.5f };
    int activeHeadCount = 3;
    float energySmoothed = 0.0f;
    float feedbackSmoothed = 0.0f;
    float bbdJitterSamples = 1.0f;
    bool stereoFlip = false;
};

} // namespace mkdub
