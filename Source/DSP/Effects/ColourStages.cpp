#include "ColourStages.h"

namespace mkdub
{

// ---------------------------------------------------------------------------
// ColourEngine
// ---------------------------------------------------------------------------

void ColourEngine::prepare (double sampleRate, int maxBlock)
{
    sr = std::max (8000.0, sampleRate);
    maxBlockSize = std::max (32, maxBlock);

    tapeToneL.setCutoff (sr, 12000.0);
    tapeToneR.setCutoff (sr, 12000.0);
    dcL.prepare (sr);
    dcR.prepare (sr);

    overL.assign ((size_t) maxBlockSize * 2 + 4, 0.0f);
    overR.assign ((size_t) maxBlockSize * 2 + 4, 0.0f);
    downL.assign ((size_t) maxBlockSize + 4, 0.0f);
    downR.assign ((size_t) maxBlockSize + 4, 0.0f);

    oversamplerL.prepare();
    oversamplerR.prepare();
    oversamplerReady = true;

    // Hilbert transformer coefficient pairs (90 degree phase difference).
    static const float coeffsA[4] = { 0.6923878f, 0.93606543f, 0.98822952f, 0.99874884f };
    static const float coeffsB[4] = { 0.40219212f, 0.85617109f, 0.97229095f, 0.99528848f };

    for (int i = 0; i < 4; ++i)
    {
        hilbertAL_L[i].prepare (sr);
        hilbertAQ_L[i].prepare (sr);
        hilbertAL_R[i].prepare (sr);
        hilbertAQ_R[i].prepare (sr);

        hilbertAL_L[i].setCoefficient (coeffsA[i]);
        hilbertAQ_L[i].setCoefficient (coeffsB[i]);
        hilbertAL_R[i].setCoefficient (coeffsA[i]);
        hilbertAQ_R[i].setCoefficient (coeffsB[i]);
    }

    sideBassL.setCutoff (sr, 200.0);
    sideBassR.setCutoff (sr, 200.0);

    reset();
}

void ColourEngine::reset()
{
    satL.reset();
    satR.reset();
    tapeToneL.reset();
    tapeToneR.reset();
    dcL.reset();
    dcR.reset();

    if (oversamplerReady)
    {
        oversamplerL.reset();
        oversamplerR.reset();
    }

    crushHoldL = crushHoldR = 0.0f;
    crushCounter = 0;
    shiftPhase = 0.0;

    for (int i = 0; i < 4; ++i)
    {
        hilbertAL_L[i].reset();
        hilbertAQ_L[i].reset();
        hilbertAL_R[i].reset();
        hilbertAQ_R[i].reset();
    }

    sideBassL.reset();
    sideBassR.reset();
}

void ColourEngine::processSaturation (float* left, float* right, int numSamples,
                                      const ColourParams& params, bool hqOversample)
{
    const float driveDb = clampf (params.satDrive, 0.0f, 36.0f);
    satDriveGain = dbToGain (driveDb);
    satComp = 1.0f / std::sqrt (1.0f + satDriveGain * 0.6f);
    satType = clampi (params.satType, 0, 3);
    satMix = clampf (params.satMix, 0.0f, 1.0f);

    if (satMix <= 0.0005f)
        return;

    auto shaper = [this] (float x) noexcept -> float
    {
        const float d = satDriveGain;

        switch (satType)
        {
            case 0: // tape: soft, slightly asymmetric compression
                return fastTanh (x * d * 0.8f) * 1.06f + 0.06f * x;

            case 1: // tube: asymmetric, second harmonic
            {
                const float y = x * d;
                return y > 0.0f ? fastTanh (y) : fastTanh (y * 0.78f) * 1.12f;
            }

            case 2: // transistor: harder knee
            {
                const float y = x * d * 1.4f;
                return softClip (y) * 0.85f;
            }

            case 3: // fuzz
            default:
            {
                const float y = x * d * 2.2f;
                return y > 0.0f ? std::min (1.0f, std::tanh (y * 1.6f))
                                : std::max (-0.72f, std::tanh (y * 0.9f));
            }
        }
    };

    if (hqOversample && oversamplerReady && numSamples * 2 <= (int) overL.size())
    {
        oversamplerL.processUp (left, overL.data(), numSamples);
        oversamplerR.processUp (right, overR.data(), numSamples);

        for (int i = 0; i < numSamples * 2; ++i)
        {
            overL[(size_t) i] = shaper (overL[(size_t) i]) * satComp;
            overR[(size_t) i] = shaper (overR[(size_t) i]) * satComp;
        }

        oversamplerL.processDown (overL.data(), downL.data(), numSamples);
        oversamplerR.processDown (overR.data(), downR.data(), numSamples);

        for (int i = 0; i < numSamples; ++i)
        {
            left[i] += (downL[(size_t) i] - left[i]) * satMix;
            right[i] += (downR[(size_t) i] - right[i]) * satMix;
        }
    }
    else
    {
        for (int i = 0; i < numSamples; ++i)
        {
            const float wetL = shaper (left[i]) * satComp;
            const float wetR = shaper (right[i]) * satComp;

            left[i] += (wetL - left[i]) * satMix;
            right[i] += (wetR - right[i]) * satMix;
        }
    }

    // Tape and tube circuits lose top end as they are pushed.
    const float toneCut = clampf (16000.0f * std::exp2 (-driveDb * 0.12f), 3000.0f, 18000.0f);
    tapeToneL.setCutoff (sr, toneCut);
    tapeToneR.setCutoff (sr, toneCut);

    for (int i = 0; i < numSamples; ++i)
    {
        left[i] = dcL.process (tapeToneL.process (left[i]));
        right[i] = dcR.process (tapeToneR.process (right[i]));
    }
}

void ColourEngine::process (float* left, float* right, int numSamples, const ColourParams& params,
                            bool hqOversample)
{
    processSaturation (left, right, numSamples, params, hqOversample);

    // --- bit crusher -------------------------------------------------------
    crushMix = clampf (params.crushMix, 0.0f, 1.0f);

    if (crushMix > 0.0005f)
    {
        const float bits = clampf (params.crushBits, 4.0f, 16.0f);
        crushStep = 1.0f / std::pow (2.0f, bits - 1.0f);

        const float rate = clampf (params.crushRate, 500.0f, (float) sr);
        crushPeriod = std::max (1, (int) ((float) sr / rate));

        for (int i = 0; i < numSamples; ++i)
        {
            if (crushCounter <= 0)
            {
                crushCounter = crushPeriod;
                crushHoldL = std::round (left[i] / crushStep) * crushStep;
                crushHoldR = std::round (right[i] / crushStep) * crushStep;
            }

            --crushCounter;

            left[i] += (crushHoldL - left[i]) * crushMix;
            right[i] += (crushHoldR - right[i]) * crushMix;
        }
    }

    // --- frequency shifter -------------------------------------------------
    shiftMix = clampf (params.shiftMix, 0.0f, 1.0f);

    if (shiftMix > 0.0005f)
    {
        const float hz = clampf (params.shiftHz, -1000.0f, 1000.0f);
        const double inc = (double) hz / sr;

        for (int i = 0; i < numSamples; ++i)
        {
            shiftPhase += inc;
            if (shiftPhase >= 1.0) shiftPhase -= 1.0;
            if (shiftPhase < 0.0) shiftPhase += 1.0;

            const float c = std::cos (kTwoPiF * (float) shiftPhase);
            const float s = std::sin (kTwoPiF * (float) shiftPhase);

            float il = left[i], ql = left[i];

            for (int st = 0; st < 4; ++st)
            {
                il = hilbertAL_L[st].process (il);
                ql = hilbertAQ_L[st].process (ql);
            }

            float ir = right[i], qr = right[i];

            for (int st = 0; st < 4; ++st)
            {
                ir = hilbertAL_R[st].process (ir);
                qr = hilbertAQ_R[st].process (qr);
            }

            const float shiftedL = il * c - ql * s;
            const float shiftedR = ir * c - qr * s;

            left[i] += (shiftedL - left[i]) * shiftMix;
            right[i] += (shiftedR - right[i]) * shiftMix;
        }
    }

    // --- stereo width ------------------------------------------------------
    widthValue = clampf (params.width, 0.0f, 2.0f);
    bassMonoValue = clampf (params.bassMono, 0.0f, 1.0f);

    if (std::abs (widthValue - 1.0f) > 0.001f || bassMonoValue > 0.001f)
    {
        for (int i = 0; i < numSamples; ++i)
        {
            float mid = 0.5f * (left[i] + right[i]);
            float side = 0.5f * (left[i] - right[i]);

            if (bassMonoValue > 0.001f)
            {
                // Remove low frequency content from the side signal so the bass
                // stays centred and mono compatible.
                const float lowL = sideBassL.process (side);
                const float lowR = sideBassR.process (side);
                const float low = 0.5f * (lowL + lowR);
                side -= low * bassMonoValue;
            }

            side *= widthValue;
            left[i] = mid + side;
            right[i] = mid - side;
        }
    }
}

// ---------------------------------------------------------------------------
// DubFilterStage - the console filter
// ---------------------------------------------------------------------------

void DubFilterStage::prepare (double sampleRate)
{
    sr = std::max (8000.0, sampleRate);
    filterL.prepare (sr);
    filterR.prepare (sr);
    reset();
}

void DubFilterStage::reset()
{
    filterL.reset();
    filterR.reset();
    lfoPhase = 0.0;
}

void DubFilterStage::process (float* left, float* right, int numSamples,
                              int mode, float cutoffHz, float resonance,
                              float sweepAmount, float sweepRate)
{
    const bool bypass = cutoffHz > 17500.0f && resonance < 0.02f && sweepAmount < 0.001f
                        && mode == 0;

    if (bypass)
        return;

    lfoPhase += (double) sweepRate * (double) numSamples / sr;
    if (lfoPhase >= 1.0) lfoPhase -= std::floor (lfoPhase);

    const float lfo = std::sin (kTwoPiF * (float) lfoPhase);
    const float sweepOct = lfo * sweepAmount * 2.2f;
    const float cut = clampf (cutoffHz * std::exp2 (sweepOct), 25.0f, (float) (sr * 0.45));

    filterL.setParams (cut, clampf (resonance, 0.0f, 1.0f), 1.0f);
    filterR.setParams (cut, clampf (resonance, 0.0f, 1.0f), 1.0f);

    const int m = clampi (mode, 0, 2);

    for (int i = 0; i < numSamples; ++i)
    {
        const auto ol = filterL.process (left[i]);
        const auto orr = filterR.process (right[i]);

        if (m == 0)      { left[i] = ol.lp; right[i] = orr.lp; }
        else if (m == 1) { left[i] = ol.hp; right[i] = orr.hp; }
        else             { left[i] = ol.bp * 1.6f; right[i] = orr.bp * 1.6f; }
    }
}

// ---------------------------------------------------------------------------
// MasterLimiter
// ---------------------------------------------------------------------------

void MasterLimiter::prepare (double sampleRate)
{
    sr = std::max (8000.0, sampleRate);
    attackCoeff = (float) (1.0 - std::exp (-1.0 / (0.0005 * sr)));
    releaseCoeff = (float) (1.0 - std::exp (-1.0 / (0.120 * sr)));
    reset();
}

void MasterLimiter::reset()
{
    gainEnvelope = 1.0f;
    peakSmoothed = 0.0f;
    gainReductionSmoothed = 1.0f;
}

void MasterLimiter::process (float* left, float* right, int numSamples, float gainDb, bool enabled)
{
    const float gain = dbToGain (clampf (gainDb, -60.0f, 24.0f));

    for (int i = 0; i < numSamples; ++i)
    {
        float l = left[i] * gain;
        float r = right[i] * gain;

        const float peak = std::max (std::abs (l), std::abs (r));

        if (enabled)
        {
            // 0.98 leaves a hair of headroom before the final clip.
            const float target = peak > 0.98f ? 0.98f / peak : 1.0f;
            const float coeff = target < gainEnvelope ? attackCoeff : releaseCoeff;
            gainEnvelope += coeff * (target - gainEnvelope);
            gainEnvelope = clampf (gainEnvelope, 0.05f, 1.0f);

            l *= gainEnvelope;
            r *= gainEnvelope;
        }

        // Absolute safety: the asymptote stage cannot reach full scale, so no
        // clipped sample ever leaves the plug-in.
        left[i] = asymptoteClip (l);
        right[i] = asymptoteClip (r);

        peakSmoothed += 0.002f * (peak - peakSmoothed);
        gainReductionSmoothed += 0.002f * (gainEnvelope - gainReductionSmoothed);

        // Per-channel peaks with fast attack and a slow, VU-like decay.
        const float rectL = std::abs (left[i]);
        const float rectR = std::abs (right[i]);
        peakL = rectL > peakL ? rectL : peakL + 0.0016f * (rectL - peakL);
        peakR = rectR > peakR ? rectR : peakR + 0.0016f * (rectR - peakR);
    }

    peakL = sanitise (peakL);
    peakR = sanitise (peakR);

    peakSmoothed = sanitise (peakSmoothed);
    gainReductionSmoothed = sanitise (gainReductionSmoothed);
}

} // namespace mkdub
