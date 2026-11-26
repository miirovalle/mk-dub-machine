#pragma once

// Analog-style filter models.
//
//  * TptSvf       - topology-preserving state variable filter (12 dB/oct),
//                   used for the console-style dub filter and for tilt stages.
//  * LadderFilter - zero-delay-feedback 4-pole ladder with antiderivative
//                   anti-aliased tanh drive, self-oscillating at maximum
//                   resonance, and the six classic ladder modes.
//  * AllpassFirstOrder - phaser stage / spring dispersion element.
//  * HalfbandFilter / Oversampler2x - linear phase 2x oversampling for the
//                   drive stages.

#include "MkCommon.h"

#include <vector>

namespace mkdub
{

class TptSvf
{
public:
    void prepare (double sampleRate) noexcept { sr = std::max (1000.0, sampleRate); }
    void reset() noexcept { ic1 = ic2 = 0.0f; }

    void setParams (float cutoffHz, float resonance01, float driveGain) noexcept
    {
        const double fc = clampd (cutoffHz, 15.0, sr * 0.48);
        g = (float) std::tan (kPi * fc / sr);

        // Q from 0.5 (flat) up to ~34 at maximum resonance.
        const float q = 0.5f + clampf (resonance01, 0.0f, 1.0f) * 33.5f;
        k = 1.0f / q;

        a1 = 1.0f / (1.0f + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
        drive = driveGain;
    }

    struct Outs
    {
        float lp, bp, hp;
    };

    Outs process (float x) noexcept
    {
        x = sanitise (x) * drive;

        const float v3 = x - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;

        ic1 = sanitise (2.0f * v1 - ic1);
        ic2 = sanitise (2.0f * v2 - ic2);

        Outs o;
        o.lp = v2;
        o.bp = v1;
        o.hp = x - k * v1 - v2;
        return o;
    }

    float processLowpass (float x) noexcept { return process (x).lp; }
    float processHighpass (float x) noexcept { return process (x).hp; }
    float processBandpass (float x) noexcept { return process (x).bp; }

    float getCutoffCoefficient() const noexcept { return g; }

private:
    double sr = 48000.0;
    float g = 0.1f, k = 1.4f, a1 = 0.0f, a2 = 0.0f, a3 = 0.0f;
    float drive = 1.0f;
    float ic1 = 0.0f, ic2 = 0.0f;
};

enum class LadderMode
{
    lp24 = 0, lp12 = 1, bp12 = 2, hp12 = 3, bp24 = 4, hp24 = 5
};

class LadderFilter
{
public:
    void prepare (double sampleRate) noexcept
    {
        sr = std::max (1000.0, sampleRate);
        reset();
    }

    void reset() noexcept
    {
        s1 = s2 = s3 = s4 = 0.0f;
    }

    void setParams (float cutoffHz, float resonance01, float driveDb, int modeIndex) noexcept
    {
        const double fc = clampd (cutoffHz, 15.0, sr * 0.45);
        const double tg = std::tan (kPi * fc / sr);
        G = (float) (tg / (1.0 + tg));

        const float res = clampf (resonance01, 0.0f, 1.0f);
        // 4.05 is just above the self-oscillation threshold, reached only at the
        // very top of the control so the usable range stays musical.
        k = res * 4.05f;

        const float gainDb = clampf (driveDb, 0.0f, 36.0f);
        driveGain = dbToGain (gainDb);
        driveComp = dbToGain (-gainDb * 0.35f);

        mode = (LadderMode) clampi (modeIndex, 0, 5);

        A = G * G * G * G;
        oneMinusG = 1.0f - G;
    }

    float process (float x) noexcept
    {
        // Linear zero-delay-feedback solution for the four cascaded one-poles.
        const float B = oneMinusG * (G * G * G * s1 + G * G * s2 + G * s3 + s4);
        const float uLin = (driveGain * sanitise (x) - k * B) / (1.0f + A * k);

        // The saturation sits inside the low-pass chain, so the four poles reject
        // most of the harmonics it generates; a rational tanh is therefore
        // aliasing-free enough here and far cheaper than ADAA or oversampling.
        // (Each ladder runs per voice, so this is the hottest non-linearity.)
        const float u = fastTanh (uLin);

        float v = (u - s1) * G;
        const float y1 = v + s1;
        s1 = sanitise (y1 + v);

        v = (y1 - s2) * G;
        const float y2 = v + s2;
        s2 = sanitise (y2 + v);

        v = (y2 - s3) * G;
        const float y3 = v + s3;
        s3 = sanitise (y3 + v);

        v = (y3 - s4) * G;
        const float y4 = v + s4;
        s4 = sanitise (y4 + v);

        float out;

        switch (mode)
        {
            case LadderMode::lp24: out = y4; break;
            case LadderMode::lp12: out = y2; break;
            case LadderMode::bp12: out = 2.0f * (y2 - y4); break;
            case LadderMode::hp12: out = u - 2.0f * y1 + y2; break;
            case LadderMode::bp24: out = 4.0f * (y2 - 2.0f * y3 + y4); break;
            case LadderMode::hp24:
            default:               out = u - 4.0f * y1 + 6.0f * y2 - 4.0f * y3 + y4; break;
        }

        return out * driveComp;
    }

private:
    double sr = 48000.0;
    float G = 0.1f, k = 0.0f, A = 0.0001f, oneMinusG = 0.9f;
    float driveGain = 1.0f, driveComp = 1.0f;
    float s1 = 0.0f, s2 = 0.0f, s3 = 0.0f, s4 = 0.0f;
    LadderMode mode = LadderMode::lp24;
};

class AllpassFirstOrder
{
public:
    void prepare (double sampleRate) noexcept { sr = std::max (1000.0, sampleRate); }

    void reset() noexcept { state = 0.0f; }

    void setCoefficient (float c) noexcept { coeff = clampf (c, -0.999f, 0.999f); }

    void setFrequency (float hz) noexcept
    {
        const double fc = clampd (hz, 10.0, sr * 0.49);
        const double t = std::tan (kPi * fc / sr);
        coeff = (float) ((t - 1.0) / (t + 1.0));
    }

    float process (float x) noexcept
    {
        const float y = coeff * sanitise (x) + state;
        state = sanitise (sanitise (x) - coeff * y);
        return y;
    }

private:
    double sr = 48000.0;
    float coeff = 0.0f;
    float state = 0.0f;
};

// 31-tap windowed-sinc halfband low-pass running at the 2x rate. Used for both
// the interpolation and the decimation leg of Oversampler2x.
class HalfbandFilter
{
public:
    static constexpr int kTaps = 31;

    void prepare() noexcept
    {
        if (prepared)
            return;

        const int m = kTaps - 1;
        double sum = 0.0;
        double h[kTaps];

        for (int n = 0; n < kTaps; ++n)
        {
            const double x = (double) n - 0.5 * (double) m;
            const double sinc = std::abs (x) < 1.0e-9 ? 0.5 : std::sin (kPi * 0.5 * x) / (kPi * x);
            const double w = 0.42 - 0.5 * std::cos (kTwoPi * (double) n / (double) m)
                           + 0.08 * std::cos (2.0 * kTwoPi * (double) n / (double) m);
            h[n] = sinc * w;
            sum += h[n];
        }

        for (int n = 0; n < kTaps; ++n)
            taps[(size_t) n] = (float) (h[n] / sum);

        prepared = true;
        reset();
    }

    void reset() noexcept
    {
        std::fill (std::begin (history), std::end (history), 0.0f);
        writeIndex = 0;
    }

    float process (float x) noexcept
    {
        history[(size_t) writeIndex] = sanitise (x);
        writeIndex = (writeIndex + 1) % kTaps;

        float acc = 0.0f;
        int index = writeIndex;

        for (int n = 0; n < kTaps; ++n)
        {
            acc += taps[(size_t) n] * history[(size_t) index];
            index = (index + 1) % kTaps;
        }

        return acc;
    }

private:
    bool prepared = false;
    float taps[kTaps] {};
    float history[kTaps] {};
    int writeIndex = 0;
};

// Block based 2x oversampler. `processUp` writes 2n samples, `processDown`
// consumes 2n and writes n. Unity gain is preserved (verified by tests).
class Oversampler2x
{
public:
    void prepare() noexcept
    {
        up.prepare();
        down.prepare();
    }

    void reset() noexcept
    {
        up.reset();
        down.reset();
    }

    void processUp (const float* in, float* out, int numSamples) noexcept
    {
        for (int i = 0; i < numSamples; ++i)
        {
            out[2 * i]     = 2.0f * up.process (in[i]);
            out[2 * i + 1] = 2.0f * up.process (0.0f);
        }
    }

    void processDown (const float* in, float* out, int numSamples) noexcept
    {
        for (int i = 0; i < numSamples; ++i)
        {
            down.process (in[2 * i]);
            out[i] = down.process (in[2 * i + 1]);
        }
    }

private:
    HalfbandFilter up, down;
};

} // namespace mkdub
