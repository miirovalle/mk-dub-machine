#pragma once

// Insert modulation effects, processed in series on the main bus:
//   chorus  -> phaser -> flanger -> vibrato
//
// All four share a single modulation-rate update per control chunk (32 samples).
// A chorus LFO only moves the read pointer by a few thousandths of a sample per
// chunk, so per-chunk evaluation is inaudible and saves four sin() calls per
// sample.

#include "../DelayLine.h"
#include "../Filters.h"
#include "../MkCommon.h"
#include "EffectParams.h"

namespace mkdub
{

class ModFxEngine
{
public:
    void prepare (double sampleRate);
    void reset();

    void process (float* left, float* right, int numSamples, const ModFxParams& params);

private:
    void updateLfos (const ModFxParams& params, int numSamples);

    double sr = 48000.0;

    DelayLine chorusL, chorusR;
    DelayLine flangerL, flangerR;
    DelayLine vibratoL, vibratoR;

    AllpassFirstOrder phaserL[8];
    AllpassFirstOrder phaserR[8];

    double chorusPhase = 0.0, flangerPhase = 0.0, vibratoPhase = 0.0, phaserPhase = 0.0;
    float chorusLfo = 0.0f, chorusLfo90 = 0.0f;
    float flangerLfo = 0.0f, flangerLfo90 = 0.0f;
    float vibratoLfo = 0.0f, vibratoLfo90 = 0.0f;
    float phaserLfo = 0.0f, phaserLfo90 = 0.0f;

    float chorusMix = 0.0f, flangerMix = 0.0f, vibratoMix = 0.0f, phaserMix = 0.0f;
    float chorusDepthMs = 4.0f, flangerDepthMs = 3.0f, vibratoDepthMs = 2.5f;
    float phaserDepth = 0.6f, phaserFeedback = 0.45f;
    float flangerFeedback = 0.38f;

    float phaserFbL = 0.0f, phaserFbR = 0.0f;
};

} // namespace mkdub
