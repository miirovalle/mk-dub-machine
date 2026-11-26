#include "ReverbEngine.h"

namespace mkdub
{

namespace
{
    // Classic mutually prime delay lengths (in milliseconds) for a dense FDN.
    const float kPlateMs[8] = { 29.7f, 37.1f, 41.1f, 43.7f, 47.9f, 53.3f, 59.9f, 67.7f };

    inline void fastHadamard8 (float* v) noexcept
    {
        for (int step = 1; step < 8; step <<= 1)
        {
            for (int i = 0; i < 8; i += step * 2)
            {
                for (int j = 0; j < step; ++j)
                {
                    const float a = v[i + j];
                    const float b = v[i + j + step];
                    v[i + j] = a + b;
                    v[i + j + step] = a - b;
                }
            }
        }

        // Orthonormal scaling keeps the loop energy constant.
        constexpr float kScale = 0.35355339f;

        for (int i = 0; i < 8; ++i)
            v[i] *= kScale;
    }
} // namespace

void ReverbEngine::prepare (double sampleRate)
{
    sr = std::max (8000.0, sampleRate);

    preDelayL.prepare ((int) (sr * 0.25) + 8);
    preDelayR.prepare ((int) (sr * 0.25) + 8);

    for (int i = 0; i < kLines; ++i)
        plate[i].prepare ((int) (sr * kPlateMs[i] / 1000.0f * 1.2f) + 64);

    for (int i = 0; i < kSprings; ++i)
    {
        springLine[i].prepare ((int) (sr * 0.075) + 64);
        springDamp[i].setCutoff (sr, 6000.0);

        for (int a = 0; a < kDispersion; ++a)
            springDisp[i][a].prepare (sr);
    }

    for (int i = 0; i < 2; ++i)
    {
        plateDiffL[i].prepare (sr);
        plateDiffR[i].prepare (sr);
    }

    diffusionA.prepare (sr);
    diffusionB.prepare (sr);
    diffusionA.setCoefficient (0.55f);
    diffusionB.setCoefficient (-0.48f);

    plateDiffL[0].setCoefficient (0.62f);
    plateDiffL[1].setCoefficient (-0.55f);
    plateDiffR[0].setCoefficient (0.58f);
    plateDiffR[1].setCoefficient (-0.52f);

    springHpL.setCutoff (sr, 120.0);
    springHpR.setCutoff (sr, 120.0);

    shiftLineL.prepare (4096);
    shiftLineR.prepare (4096);

    // Fixed dispersion for the spring: coefficient sequences produce the chirp.
    static const float kDispCoeffs[kDispersion] = { 0.68f, 0.62f, 0.56f, 0.50f, 0.44f, 0.38f };

    for (int i = 0; i < kSprings; ++i)
        for (int a = 0; a < kDispersion; ++a)
            springDisp[i][a].setCoefficient (kDispCoeffs[a] * (i == 0 ? 1.0f : 0.92f));

    reset();
}

void ReverbEngine::reset()
{
    preDelayL.reset();
    preDelayR.reset();

    for (auto& line : plate)
        line.reset();

    for (auto& line : springLine)
        line.reset();

    for (auto& d : damp)
        d.reset();

    for (auto& d : springDamp)
        d.reset();

    springHpL.reset();
    springHpR.reset();
    plateDiffL[0].reset();
    plateDiffL[1].reset();
    plateDiffR[0].reset();
    plateDiffR[1].reset();
    diffusionA.reset();
    diffusionB.reset();
    shiftLineL.reset();
    shiftLineR.reset();

    springStateL = springStateR = 0.0f;
    energySmoothed = 0.0f;
    mode = -1;
    shiftPhaseL = 0.0;
}

void ReverbEngine::updateDerived (const ReverbParams& p, int numSamples)
{
    const int newMode = clampi (p.mode, 0, 2);

    if (newMode != mode)
    {
        // Only happens when the user turns the type switch: reuse the buffers
        // rather than allocating, and clear them so the old tail cannot leak.
        reset();
        mode = newMode;
    }

    const float size = clampf (p.size, 0.0f, 1.0f);
    const float dampAmount = clampf (p.damp, 0.0f, 1.0f);

    preDelaySamples = clampf (p.preDelayMs, 0.0f, 200.0f) * (float) sr / 1000.0f;
    widthMix = clampf (p.width, 0.0f, 1.0f);
    modDepth = clampf (p.modAmount, 0.0f, 1.0f);
    shimmerAmount = clampf (p.shimmer, 0.0f, 1.0f);

    // Plate: delays grow with size, feedback sets the decay time.
    for (int i = 0; i < kLines; ++i)
    {
        const float baseSamples = kPlateMs[i] * (float) sr / 1000.0f;
        plateLength[i] = baseSamples * (0.45f + 0.55f * size);
        plateGain[i] = 1.0f;
        plateModPhase[i] = (float) i * 0.137f;
        plateModInc[i] = (0.21f + 0.043f * (float) i) / (float) sr;
    }

    plateFeedback = 0.62f + 0.368f * size;

    const float dampCut = 15000.0f * std::exp2 (-dampAmount * 4.2f);

    for (int i = 0; i < kLines; ++i)
        damp[i].setCutoff (sr, dampCut * (i % 2 == 0 ? 1.0f : 0.82f));

    // Spring: two tanks with slightly different lengths and a band-limited loop.
    springLength[0] = (0.043f + 0.016f * size) * (float) sr;
    springLength[1] = (0.049f + 0.019f * size) * (float) sr;
    springFeedback = 0.55f + 0.42f * size;

    const float springCut = 9000.0f * std::exp2 (-dampAmount * 3.0f);

    for (int i = 0; i < kSprings; ++i)
        springDamp[i].setCutoff (sr, springCut);

    // The modulation is slow, so one sin() per line per control chunk is plenty.
    for (int l = 0; l < kLines; ++l)
    {
        plateModPhase[l] += plateModInc[l] * (float) numSamples;
        if (plateModPhase[l] >= 1.0f) plateModPhase[l] -= 1.0f;

        plateModOffset[l] = std::sin (kTwoPiF * plateModPhase[l]) * (1.0f + modDepth * 5.0f);
    }
}

void ReverbEngine::processSpring()
{
    const float inL = sendL;
    const float inR = sendR;

    float x0 = inL + springStateL * springFeedback;
    float x1 = inR + springStateR * springFeedback;

    for (int a = 0; a < kDispersion; ++a)
    {
        x0 = springDisp[0][a].process (x0);
        x1 = springDisp[1][a].process (x1);
    }

    springLine[0].write (x0);
    springLine[1].write (x1);

    const float t0 = springLine[0].readCubic (springLength[0]);
    const float t1 = springLine[1].readCubic (springLength[1]);

    // A second tap gives the double-chirp of a real two-spring tank. It is only
    // used for the output: putting it inside the feedback path would multiply the
    // loop gain and make the tank explode.
    const float t0b = springLine[0].readCubic (springLength[0] * 0.53f) * 0.35f;
    const float t1b = springLine[1].readCubic (springLength[1] * 0.57f) * 0.35f;

    float outL = t0 + t0b;
    float outR = t1 + t1b;

    // The tank is saturating by nature; tanh also guarantees the loop can never
    // run away whatever the user does with the size control.
    springStateL = springDamp[0].process (fastTanh (t0));
    springStateR = springDamp[1].process (fastTanh (t1));

    // Sub-sonic protection: the tank should never carry DC.
    outL = springHpL.process (outL);
    outR = springHpR.process (outR);

    const float mid = 0.5f * (outL + outR);
    const float side = 0.5f * (outL - outR) * widthMix;
    wetL = mid + side;
    wetR = mid - side;
}

void ReverbEngine::processPlate (bool shimmer)
{
    float v[kLines];
    const float shimmerFeedback = shimmer ? shimmerAmount * 0.55f : 0.0f;

    // Input diffusion keeps the early part of the tail from sounding grainy.
    float inL = plateDiffL[0].process (sendL);
    inL = plateDiffL[1].process (inL);
    float inR = plateDiffR[0].process (sendR);
    inR = plateDiffR[1].process (inR);
    inL = diffusionA.process (inL);
    inR = diffusionB.process (inR);

    float accL = 0.0f, accR = 0.0f;

    for (int l = 0; l < kLines; ++l)
    {
        const float d = clampf (plateLength[l] + plateModOffset[l], 8.0f,
                                (float) plate[l].getMaxDelaySamples() - 4.0f);

        v[l] = damp[l].process (plate[l].readLinear (d));

        if ((l & 1) == 0) accL += v[l];
        else              accR += v[l];
    }

    accL *= 0.35f;
    accR *= 0.35f;

    float shiftedL = accL, shiftedR = accR;

    if (shimmerFeedback > 0.0f)
    {
        // Two overlapping grains reading twice as fast = +12 semitones.
        constexpr double kWindow = 1024.0;

        shiftLineL.write (accL);
        shiftLineR.write (accR);

        const double p1 = shiftPhaseL;
        const double p2 = shiftPhaseL + 0.5 < 1.0 ? shiftPhaseL + 0.5 : shiftPhaseL - 0.5;

        const float g1 = (float) std::sin (kPi * p1);
        const float g2 = (float) std::sin (kPi * p2);

        const double d1 = (1.0 - p1) * kWindow;
        const double d2 = (1.0 - p2) * kWindow;

        shiftedL = shiftLineL.readLinear (d1) * g1 + shiftLineL.readLinear (d2) * g2;
        shiftedR = shiftLineR.readLinear (d1) * g1 + shiftLineR.readLinear (d2) * g2;

        shiftPhaseL += 1.0 / kWindow;
        if (shiftPhaseL >= 1.0) shiftPhaseL -= 1.0;
    }

    // Hadamard feedback; the damping filters have already been applied on read.
    fastHadamard8 (v);

    for (int l = 0; l < kLines; ++l)
    {
        const float input = ((l & 1) == 0) ? inL : inR;
        const float shimmerIn = ((l & 1) == 0) ? shiftedL : shiftedR;

        plate[l].write (input * 0.15f
                        + shimmerIn * shimmerFeedback * 0.25f
                        + v[l] * plateFeedback);
    }

    wetL = accL + shiftedL * shimmerFeedback * 0.35f;
    wetR = accR + shiftedR * shimmerFeedback * 0.35f;
}

void ReverbEngine::process (float* left, float* right, int numSamples, const ReverbParams& params)
{
    updateDerived (params, numSamples);

    const float send = clampf (params.send, 0.0f, 1.0f);
    const float ret = clampf (params.returnLevel, 0.0f, 1.0f);

    for (int i = 0; i < numSamples; ++i)
    {
        const float inL = left[i] * send;
        const float inR = right[i] * send;

        preDelayL.write (inL);
        preDelayR.write (inR);

        if (preDelaySamples > 1.0f)
        {
            sendL = preDelayL.readLinear (preDelaySamples);
            sendR = preDelayR.readLinear (preDelaySamples);
        }
        else
        {
            sendL = inL;
            sendR = inR;
        }

        if (mode == 0)
            processSpring();
        else
            processPlate (mode == 2);

        // The shimmer grain crossfade can dip; trim it slightly.
        const float trim = mode == 2 ? 0.9f : 1.0f;

        left[i] += wetL * ret * trim;
        right[i] += wetR * ret * trim;

        energySmoothed += 0.001f * (std::abs (wetL) + std::abs (wetR) - energySmoothed);
    }

    energySmoothed = sanitise (energySmoothed);
}

} // namespace mkdub
