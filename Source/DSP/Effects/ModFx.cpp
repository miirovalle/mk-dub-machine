#include "ModFx.h"

namespace mkdub
{

void ModFxEngine::prepare (double sampleRate)
{
    sr = std::max (8000.0, sampleRate);

    chorusL.prepare ((int) (sr * 0.06) + 32);
    chorusR.prepare ((int) (sr * 0.06) + 32);
    flangerL.prepare ((int) (sr * 0.03) + 32);
    flangerR.prepare ((int) (sr * 0.03) + 32);
    vibratoL.prepare ((int) (sr * 0.03) + 32);
    vibratoR.prepare ((int) (sr * 0.03) + 32);

    for (int i = 0; i < 8; ++i)
    {
        phaserL[i].prepare (sr);
        phaserR[i].prepare (sr);
    }

    reset();
}

void ModFxEngine::reset()
{
    chorusL.reset();
    chorusR.reset();
    flangerL.reset();
    flangerR.reset();
    vibratoL.reset();
    vibratoR.reset();

    for (int i = 0; i < 8; ++i)
    {
        phaserL[i].reset();
        phaserR[i].reset();
    }

    chorusPhase = flangerPhase = vibratoPhase = phaserPhase = 0.0;
    phaserFbL = phaserFbR = 0.0f;
}

void ModFxEngine::updateLfos (const ModFxParams& p, int numSamples)
{
    chorusMix = clampf (p.chorusMix, 0.0f, 1.0f);
    flangerMix = clampf (p.flangerMix, 0.0f, 1.0f);
    vibratoMix = clampf (p.vibratoMix, 0.0f, 1.0f);
    phaserMix = clampf (p.phaserMix, 0.0f, 1.0f);

    chorusDepthMs = 0.6f + clampf (p.chorusDepth, 0.0f, 1.0f) * 7.5f;
    flangerDepthMs = 0.2f + clampf (p.flangerDepth, 0.0f, 1.0f) * 5.0f;
    vibratoDepthMs = clampf (p.vibratoDepth, 0.0f, 1.0f) * 4.0f;
    phaserDepth = clampf (p.phaserDepth, 0.0f, 1.0f);
    phaserFeedback = clampf (p.phaserFeedback, 0.0f, 0.95f);
    flangerFeedback = clampf (p.flangerFeedback, 0.0f, 0.95f);

    const double n = (double) numSamples;

    chorusPhase += (double) p.chorusRate * n / sr;
    flangerPhase += (double) p.flangerRate * n / sr;
    vibratoPhase += (double) p.vibratoRate * n / sr;
    phaserPhase += (double) p.phaserRate * n / sr;

    if (chorusPhase >= 1.0) chorusPhase -= std::floor (chorusPhase);
    if (flangerPhase >= 1.0) flangerPhase -= std::floor (flangerPhase);
    if (vibratoPhase >= 1.0) vibratoPhase -= std::floor (vibratoPhase);
    if (phaserPhase >= 1.0) phaserPhase -= std::floor (phaserPhase);

    chorusLfo = std::sin (kTwoPiF * (float) chorusPhase);
    chorusLfo90 = std::sin (kTwoPiF * (float) chorusPhase + kPiF * 0.5f);
    flangerLfo = std::sin (kTwoPiF * (float) flangerPhase);
    flangerLfo90 = std::sin (kTwoPiF * (float) flangerPhase + kPiF * 0.5f);
    vibratoLfo = std::sin (kTwoPiF * (float) vibratoPhase);
    vibratoLfo90 = std::sin (kTwoPiF * (float) vibratoPhase + kPiF * 0.5f);
    phaserLfo = std::sin (kTwoPiF * (float) phaserPhase);
    phaserLfo90 = std::sin (kTwoPiF * (float) phaserPhase + kPiF * 0.5f);
}

void ModFxEngine::process (float* left, float* right, int numSamples, const ModFxParams& params)
{
    updateLfos (params, numSamples);

    const bool doChorus = chorusMix > 0.0005f;
    const bool doPhaser = phaserMix > 0.0005f;
    const bool doFlanger = flangerMix > 0.0005f;
    const bool doVibrato = vibratoMix > 0.0005f;

    if (! (doChorus || doPhaser || doFlanger || doVibrato))
        return;

    const float chorusBase = 0.012f * (float) sr;
    const float chorusDepth = chorusDepthMs * 0.001f * (float) sr * 0.5f;
    const float flangerBase = 0.0018f * (float) sr;
    const float flangerDepth = flangerDepthMs * 0.001f * (float) sr * 0.5f;
    const float vibratoBase = 0.0055f * (float) sr;
    const float vibratoDepth = vibratoDepthMs * 0.001f * (float) sr * 0.5f;

    // Phaser sweep: two decades around 600 Hz, driven by the LFO.
    const float phaserBase = 620.0f;
    const float phaserFreq = phaserBase * std::exp2 (phaserLfo * phaserDepth * 2.2f);
    const float phaserFreq90 = phaserBase * std::exp2 (phaserLfo90 * phaserDepth * 2.2f);

    for (int i = 0; i < 8; ++i)
    {
        phaserL[i].setFrequency (phaserFreq);
        phaserR[i].setFrequency (phaserFreq90);
    }

    for (int i = 0; i < numSamples; ++i)
    {
        float l = left[i];
        float r = right[i];

        if (doChorus)
        {
            chorusL.write (l);
            chorusR.write (r);

            const float d1 = chorusBase + chorusDepth * (chorusLfo * 0.5f + 0.5f);
            const float d2 = chorusBase + chorusDepth * (chorusLfo90 * 0.5f + 0.5f);
            const float d3 = chorusBase + chorusDepth * (-chorusLfo * 0.5f + 0.5f) * 0.7f;

            const float wetL = (chorusL.readLinear (d1) + chorusL.readLinear (d2) * 0.7f
                              + chorusL.readLinear (d3) * 0.5f) * 0.55f;
            const float wetR = (chorusR.readLinear (d2) + chorusR.readLinear (d1) * 0.7f
                              + chorusR.readLinear (d3) * 0.5f) * 0.55f;

            l = l + (wetL - l) * chorusMix;
            r = r + (wetR - r) * chorusMix;
        }

        if (doPhaser)
        {
            float pl = l + phaserFbL * phaserFeedback;
            float pr = r + phaserFbR * phaserFeedback;

            for (int s = 0; s < 8; ++s)
            {
                pl = phaserL[s].process (pl);
                pr = phaserR[s].process (pr);
            }

            phaserFbL = sanitise (pl) * 0.6f;
            phaserFbR = sanitise (pr) * 0.6f;

            l = l + (pl - l) * phaserMix;
            r = r + (pr - r) * phaserMix;
        }

        if (doFlanger)
        {
            const float dl = flangerBase + flangerDepth * (flangerLfo * 0.5f + 0.5f);
            const float dr = flangerBase + flangerDepth * (flangerLfo90 * 0.5f + 0.5f);

            const float wetL = flangerL.readLinear (dl);
            const float wetR = flangerR.readLinear (dr);

            // Read first, then write input plus the damped feedback.
            flangerL.write (l + wetL * flangerFeedback);
            flangerR.write (r + wetR * flangerFeedback);

            l = l + (wetL - l) * flangerMix;
            r = r + (wetR - r) * flangerMix;
        }

        if (doVibrato)
        {
            vibratoL.write (l);
            vibratoR.write (r);

            const float dl = vibratoBase + vibratoDepth * vibratoLfo;
            const float dr = vibratoBase + vibratoDepth * vibratoLfo90;

            const float wetL = vibratoL.readLinear (dl);
            const float wetR = vibratoR.readLinear (dr);

            l = l + (wetL - l) * vibratoMix;
            r = r + (wetR - r) * vibratoMix;
        }

        left[i] = l;
        right[i] = r;
    }
}

} // namespace mkdub
