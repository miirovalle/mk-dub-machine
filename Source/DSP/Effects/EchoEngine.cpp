#include "EchoEngine.h"

namespace mkdub
{

void EchoEngine::prepare (double sampleRate, float maxDelaySeconds)
{
    sr = std::max (8000.0, sampleRate);
    maxDelaySamples = (float) (sr * (double) maxDelaySeconds);

    lineL.prepare ((int) maxDelaySamples + 32);
    lineR.prepare ((int) maxDelaySamples + 32);

    const int shortSize = (int) (sr * 0.9) + 32;
    shortL.prepare (shortSize);
    shortR.prepare (shortSize);

    loopFilterL.prepare (sr);
    loopFilterR.prepare (sr);
    toneL.setCutoff (sr, 6000.0);
    toneR.setCutoff (sr, 6000.0);
    ageL.setCutoff (sr, 9000.0);
    ageR.setCutoff (sr, 9000.0);
    preL.setCutoff (sr, 2500.0);
    preR.setCutoff (sr, 2500.0);
    postL.setCutoff (sr, 6000.0);
    postR.setCutoff (sr, 6000.0);
    dcL.prepare (sr);
    dcR.prepare (sr);

    reset();
}

void EchoEngine::reset()
{
    lineL.reset();
    lineR.reset();
    shortL.reset();
    shortR.reset();

    loopFilterL.reset();
    loopFilterR.reset();
    toneL.reset();
    toneR.reset();
    ageL.reset();
    ageR.reset();
    preL.reset();
    preR.reset();
    postL.reset();
    postR.reset();
    dcL.reset();
    dcR.reset();

    wowPhase = flutterPhase = jitterPhase = filterLfoPhase = 0.0;
    energySmoothed = 0.0f;
    feedbackSmoothed = 0.0f;
}

void EchoEngine::updateDerived (const EchoParams& p)
{
    const float timeMs = clampf (p.timeMs, 5.0f, 2000.0f);
    delaySamples = std::min (timeMs * (float) sr / 1000.0f, maxDelaySamples - 64.0f);

    const float tapeAge = clampf (p.tapeAge, 0.0f, 1.0f);
    const float wow = clampf (p.wowFlutter, 0.0f, 1.0f);

    // Wow (slow) and flutter (fast) share one depth. The maximum deviation is
    // about 3.5 ms on a fully aged machine - that is the pitch drift you hear.
    modDepthSamples = wow * 0.0018f * (float) sr * (0.4f + tapeAge * 1.2f);

    wowInc = 0.37 / sr;
    flutterInc = 5.3 / sr;
    jitterInc = 37.0 / sr;

    const float tone = clampf (p.tone, 0.0f, 1.0f);
    const float toneCut = 320.0f * std::exp2 (tone * 5.6f);
    const float ageCut = 15000.0f * std::exp2 (-tapeAge * 3.2f);
    const float loopCut = std::min (toneCut, ageCut);

    toneL.setCutoff (sr, loopCut);
    toneR.setCutoff (sr, loopCut);
    ageL.setCutoff (sr, std::min (loopCut * 1.6f, 18000.0f));
    ageR.setCutoff (sr, std::min (loopCut * 1.6f, 18000.0f));

    // BBD companding corner and de-emphasis follow the same tone control.
    const float compCut = std::min (2600.0f * std::exp2 (tone * 1.4f), 12000.0f);
    preL.setCutoff (sr, compCut);
    preR.setCutoff (sr, compCut);
    postL.setCutoff (sr, compCut * 0.7f);
    postR.setCutoff (sr, compCut * 0.7f);

    const float driveDb = clampf (p.drive, 0.0f, 1.0f) * 20.0f;
    driveGain = dbToGain (driveDb);
    driveComp = 1.35f / std::sqrt (driveGain + 1.0f);

    feedbackGain = p.infinite ? 1.0f : clampf (p.feedback, 0.0f, 1.15f);

    const int heads = clampi (p.heads, 1, 7);
    const float spread = 0.45f + 0.55f * clampf (p.headSpread, 0.0f, 1.0f);
    const float width = clampf (p.width, 0.0f, 1.0f);

    activeHeadCount = 0;
    const float pans[3] = { -width, 0.0f, width };

    for (int i = 0; i < 3; ++i)
    {
        const bool active = (heads & (1 << i)) != 0;
        headGains[i] = active ? 1.0f : 0.0f;
        headSamples[i] = delaySamples * ((float) (i + 1) / 3.0f) * spread;
        headTimes[i] = headSamples[i] / (float) sr;

        const float angle = (pans[i] * 0.5f + 0.5f) * kPiF * 0.5f;
        headPanL[i] = std::cos (angle);
        headPanR[i] = std::sin (angle);

        if (active)
            ++activeHeadCount;
    }

    if (activeHeadCount == 0)
    {
        headGains[0] = 1.0f;
        activeHeadCount = 1;
    }

    // Dub feedback filter: a resonant low-pass whose corner breathes with the
    // depth control, which is what makes a dub echo "talk".
    const float depth = clampf (p.dubDepth, 0.0f, 1.0f);
    filterLfoInc = (0.06 + depth * 0.55) / sr;

    const float lfo = std::sin (kTwoPiF * (float) filterLfoPhase);
    const float base = 420.0f * std::exp2 (depth * 4.2f);
    const float cutoff = clampf (base * std::exp2 (lfo * 1.2f * depth), 60.0f, 16000.0f);

    loopFilterL.setParams (cutoff, 0.05f + depth * 0.55f, 1.0f);
    loopFilterR.setParams (cutoff, 0.05f + depth * 0.55f, 1.0f);

    feedbackSmoothed += 0.25f * (feedbackGain - feedbackSmoothed);
}

void EchoEngine::process (float* left, float* right, int numSamples, const EchoParams& p)
{
    updateDerived (p);

    const float send = clampf (p.send, 0.0f, 1.0f);
    const float ret = clampf (p.returnLevel, 0.0f, 1.2f);
    const float width = clampf (p.width, 0.0f, 1.0f);
    const bool freeze = p.freeze;
    const bool dubActive = p.dubDepth > 0.01f;
    const bool pingPong = (p.mode == 2);
    const bool bbd = (p.mode == 1);
    const bool hybrid = (p.mode == 3);
    const float fb = feedbackGain;

    float energy = energySmoothed;

    for (int i = 0; i < numSamples; ++i)
    {
        wowPhase += wowInc;
        if (wowPhase >= 1.0) wowPhase -= 1.0;
        flutterPhase += flutterInc;
        if (flutterPhase >= 1.0) flutterPhase -= 1.0;
        jitterPhase += jitterInc;
        if (jitterPhase >= 1.0) jitterPhase -= 1.0;

        const float modSamples = (float) (((double) std::sin (kTwoPi * wowPhase) * 0.75
                                         + (double) std::sin (kTwoPi * flutterPhase) * 0.25) * (double) modDepthSamples);

        const float inL = freeze ? 0.0f : left[i] * send;
        const float inR = freeze ? 0.0f : right[i] * send;

        float outL = 0.0f, outR = 0.0f;
        float rawL = 0.0f, rawR = 0.0f;

        // ---- 1. read ------------------------------------------------------
        if (pingPong)
        {
            outL = lineL.readCubic (delaySamples + modSamples * 0.8);
            outR = lineR.readCubic (delaySamples * 0.997 + modSamples * 0.8);
            rawL = outR;  // cross feed
            rawR = outL;
        }
        else if (bbd)
        {
            const float jitter = (float) ((double) std::sin (kTwoPi * jitterPhase) * 0.35
                                        + (double) std::sin (kTwoPi * jitterPhase * 2.7) * 0.18);
            const float t = delaySamples + modSamples * 0.55f + jitter;

            outL = postL.process (lineL.readCubic (t));
            outR = postR.process (lineR.readCubic (t + 0.4));
            rawL = outL;
            rawR = outR;
        }
        else
        {
            const float s0 = headSamples[0] + modSamples;
            const float s1 = headSamples[1] + modSamples;
            const float s2 = headSamples[2] + modSamples;

            const float aL = lineL.readCubic (s0);
            const float bL = lineL.readCubic (s1);
            const float cL = lineL.readCubic (s2);
            const float aR = lineR.readCubic (s0 * 1.001);
            const float bR = lineR.readCubic (s1 * 1.001);
            const float cR = lineR.readCubic (s2 * 1.001);

            outL = aL * headPanL[0] * headGains[0] + bL * headPanL[1] * headGains[1]
                 + cL * headPanL[2] * headGains[2];
            outR = aR * headPanR[0] * headGains[0] + bR * headPanR[1] * headGains[1]
                 + cR * headPanR[2] * headGains[2];

            // The last active head drives the loop; feeding back the sum of all
            // heads would multiply the loop gain by the head count.
            if (headGains[2] > 0.0f)      { rawL = cL; rawR = cR; }
            else if (headGains[1] > 0.0f) { rawL = bL; rawR = bR; }
            else                          { rawL = aL; rawR = aR; }

            if (hybrid)
            {
                const float shortTap = headSamples[0] * 0.42f + modSamples * 1.6f;
                outL += postL.process (lineL.readCubic (shortTap)) * 0.55f;
                outR += postR.process (lineR.readCubic (shortTap * 1.004f)) * 0.55f;
            }
        }

        // ---- 2. dub feedback network -------------------------------------
        float fbL = rawL * fb;
        float fbR = rawR * fb;

        fbL = ageL.process (toneL.process (fbL));
        fbR = ageR.process (toneR.process (fbR));

        fbL = dcL.process (fbL);
        fbR = dcR.process (fbR);

        if (dubActive)
        {
            fbL = loopFilterL.process (fbL).lp;
            fbR = loopFilterR.process (fbR).lp;
        }

        // Saturation bounds the loop: feedback above unity self-oscillates but
        // can never run away, which is exactly the analog behaviour.
        fbL = fastTanh (fbL * driveGain) * driveComp;
        fbR = fastTanh (fbR * driveGain) * driveComp;

        // ---- 3. write -----------------------------------------------------
        if (pingPong)
        {
            lineL.write (inL + inR * 0.35f + fbL);
            lineR.write (inR * 0.35f + fbR);
        }
        else if (bbd)
        {
            const float encL = inL + 0.55f * (inL - preL.process (inL));
            const float encR = inR + 0.55f * (inR - preR.process (inR));
            lineL.write (encL + fbL);
            lineR.write (encR + fbR);
        }
        else
        {
            lineL.write (inL + fbL);
            lineR.write (inR + fbR);
        }

        const float mid = 0.5f * (outL + outR);
        const float side = 0.5f * (outL - outR) * width;

        outL = (mid + side) * ret;
        outR = (mid - side) * ret;

        left[i] += outL;
        right[i] += outR;

        energy += 0.002f * (std::abs (outL) + std::abs (outR) - energy);
    }

    energySmoothed = sanitise (energy);
}

} // namespace mkdub
