#include "TestHarness.h"

#include "DSP/Effects/ColourStages.h"
#include "DSP/Effects/EchoEngine.h"
#include "DSP/Effects/ModFx.h"
#include "DSP/Effects/ReverbEngine.h"
#include "DSP/Filters.h"

#include <algorithm>
#include <cmath>
#include <vector>

using namespace mkdub;

namespace
{
    constexpr double kSr = 48000.0;

    float blockEnergy (const std::vector<float>& buffer, int start, int length)
    {
        double sum = 0.0;

        for (int i = start; i < start + length && i < (int) buffer.size(); ++i)
            sum += (double) buffer[(size_t) i] * buffer[(size_t) i];

        return (float) std::sqrt (sum / (double) std::max (1, length));
    }

    double goertzel (const std::vector<float>& x, double freq)
    {
        const double w = kTwoPi * freq / kSr;
        const double c = 2.0 * std::cos (w);
        double s1 = 0.0, s2 = 0.0;

        for (float v : x)
        {
            const double s0 = (double) v + c * s1 - s2;
            s2 = s1;
            s1 = s0;
        }

        return std::sqrt (std::max (0.0, s1 * s1 + s2 * s2 - c * s1 * s2)) / (double) x.size();
    }
} // namespace

MK_TEST (bbd_echo_repeats_and_decays)
{
    EchoEngine echo;
    echo.prepare (kSr, 2.4f);

    EchoParams p;
    p.mode = 1;             // BBD: single tap, easy to locate in time
    p.timeMs = 100.0f;
    p.feedback = 0.5f;
    p.send = 1.0f;
    p.returnLevel = 1.0f;
    p.wowFlutter = 0.0f;
    p.dubDepth = 0.0f;
    p.drive = 0.0f;

    const int n = (int) (kSr * 1.0);
    std::vector<float> l (n, 0.0f), r (n, 0.0f);
    l[0] = 0.6f;
    r[0] = 0.6f;

    echo.process (l.data(), r.data(), n, p);

    const int tap = (int) (kSr * 0.1);
    const float first = blockEnergy (l, tap - 300, 600);
    const float second = blockEnergy (l, tap * 2 - 300, 600);
    const float empty = blockEnergy (l, (int) (kSr * 0.06), 600);

    MK_CHECK (first > 1.0e-4f);
    MK_CHECK (second < first);
    MK_CHECK (empty < first);
}

MK_TEST (tape_heads_land_on_the_advertised_times)
{
    EchoEngine echo;
    echo.prepare (kSr, 2.4f);

    EchoParams p;
    p.mode = 0;
    p.timeMs = 300.0f;
    p.heads = 1;            // head 1 only
    p.headSpread = 1.0f;
    p.feedback = 0.0f;
    p.wowFlutter = 0.0f;
    p.dubDepth = 0.0f;

    const int n = (int) (kSr * 0.6);
    std::vector<float> l (n, 0.0f), r (n, 0.0f);
    l[0] = 1.0f;
    r[0] = 1.0f;

    echo.process (l.data(), r.data(), n, p);

    const int expected = (int) (echo.getHeadTimeSeconds (0) * kSr);
    MK_CHECK (blockEnergy (l, expected - 400, 800) > 1.0e-4f);
    MK_CHECK (blockEnergy (l, 4, 400) < 1.0e-4f);
}

MK_TEST (infinite_feedback_self_oscillates_but_stays_bounded)
{
    EchoEngine echo;
    echo.prepare (kSr, 2.4f);

    EchoParams p;
    p.mode = 0;
    p.timeMs = 90.0f;
    p.feedback = 1.15f;
    p.infinite = true;
    p.send = 1.0f;
    p.returnLevel = 1.0f;
    p.drive = 0.6f;
    p.dubDepth = 0.5f;

    const int n = (int) (kSr * 6.0);
    std::vector<float> l (n, 0.0f), r (n, 0.0f);

    for (int i = 0; i < 64; ++i)
    {
        l[(size_t) i] = 0.5f;
        r[(size_t) i] = -0.5f;
    }

    echo.process (l.data(), r.data(), n, p);

    float peak = 0.0f;
    bool finite = true;

    for (float v : l)
    {
        peak = std::max (peak, std::abs (v));
        finite = finite && std::isfinite (v);
    }

    MK_CHECK (finite);
    MK_CHECK (peak > 0.001f);
    MK_CHECK (peak <= 1.05f);
    MK_CHECK (blockEnergy (l, (int) (kSr * 5.0), 4800) > 1.0e-4f);
}

MK_TEST (reverb_tail_decays_and_stays_finite)
{
    for (int mode = 0; mode < 3; ++mode)
    {
        ReverbEngine reverb;
        reverb.prepare (kSr);

        ReverbParams p;
        p.mode = mode;
        p.send = 1.0f;
        p.returnLevel = 1.0f;
        p.size = 0.85f;
        p.shimmer = 0.35f;

        const int n = (int) (kSr * 3.0);
        std::vector<float> l (n, 0.0f), r (n, 0.0f);

        for (int i = 0; i < 480; ++i)
        {
            l[(size_t) i] = 0.6f * std::sin (kTwoPiF * 220.0f * (float) i / (float) kSr);
            r[(size_t) i] = l[(size_t) i];
        }

        reverb.process (l.data(), r.data(), n, p);

        const float early = blockEnergy (l, (int) (kSr * 0.5), 4800);
        const float late = blockEnergy (l, (int) (kSr * 2.4), 4800);

        bool finite = true;

        for (float v : l)
            finite = finite && std::isfinite (v);

        MK_CHECK (finite);
        MK_CHECK (early > 1.0e-5f);
        MK_CHECK (late < early * 0.6f);
    }
}

MK_TEST (saturation_is_bounded_and_dc_free)
{
    ColourEngine colour;
    colour.prepare (kSr, 512);

    ColourParams p;
    p.satDrive = 36.0f;
    p.satMix = 1.0f;
    p.satType = 1;

    std::vector<float> l (4096, 0.0f), r (4096, 0.0f);

    for (size_t i = 0; i < l.size(); ++i)
    {
        l[i] = 0.8f * std::sin (kTwoPiF * 110.0f * (float) i / (float) kSr);
        r[i] = l[i];
    }

    for (int offset = 0; offset < (int) l.size(); offset += 256)
        colour.process (l.data() + offset, r.data() + offset, std::min (256, (int) l.size() - offset),
                        p, false);

    float peak = 0.0f;
    double mean = 0.0;

    for (float v : l)
    {
        peak = std::max (peak, std::abs (v));
        mean += v;
    }

    mean /= (double) l.size();

    MK_CHECK (peak <= 1.5f);
    MK_CHECK (std::abs (mean) < 0.01);
}

MK_TEST (bit_crusher_quantises_to_the_requested_depth)
{
    ColourEngine colour;
    colour.prepare (kSr, 512);

    ColourParams p;
    p.satMix = 0.0f;
    p.crushMix = 1.0f;
    p.crushBits = 4.0f;
    p.crushRate = (float) kSr;

    std::vector<float> l (1024, 0.0f), r (1024, 0.0f);

    for (size_t i = 0; i < l.size(); ++i)
    {
        l[i] = 0.7f * std::sin (kTwoPiF * 40.0f * (float) i / (float) kSr);
        r[i] = l[i];
    }

    colour.process (l.data(), r.data(), (int) l.size(), p, false);

    const float step = 1.0f / 8.0f;
    int offGrid = 0;

    for (float v : l)
    {
        const float nearest = std::round (v / step) * step;

        if (std::abs (v - nearest) > 0.001f)
            ++offGrid;
    }

    MK_CHECK (offGrid == 0);
}

MK_TEST (frequency_shifter_moves_the_partial)
{
    ColourEngine colour;
    colour.prepare (kSr, 512);

    ColourParams p;
    p.satMix = 0.0f;
    p.shiftMix = 1.0f;
    p.shiftHz = 120.0f;

    const int n = 16384;
    std::vector<float> l ((size_t) n, 0.0f), r ((size_t) n, 0.0f);

    for (int i = 0; i < n; ++i)
    {
        l[(size_t) i] = 0.5f * std::sin (kTwoPiF * 700.0f * (float) i / (float) kSr);
        r[(size_t) i] = l[(size_t) i];
    }

    colour.process (l.data(), r.data(), n, p, false);

    std::vector<float> tail (l.begin() + n / 2, l.end());
    const double shifted = goertzel (tail, 820.0);
    const double original = goertzel (tail, 700.0);

    MK_CHECK (shifted > original * 1.5);
    MK_CHECK (shifted > 0.01);
}

MK_TEST (stereo_width_controls_the_side_signal)
{
    ColourEngine colour;
    colour.prepare (kSr, 512);

    ColourParams p;
    p.satMix = 0.0f;
    p.width = 0.0f;

    std::vector<float> l (1024), r (1024);

    for (size_t i = 0; i < l.size(); ++i)
    {
        l[i] = 0.4f;
        r[i] = -0.2f;
    }

    colour.process (l.data(), r.data(), (int) l.size(), p, false);

    for (size_t i = 0; i < l.size(); ++i)
        MK_CHECK_NEAR (l[i], r[i], 1.0e-5);
}

MK_TEST (oversampler_has_unity_dc_gain)
{
    Oversampler2x up;
    up.prepare();
    up.reset();

    std::vector<float> x (512, 0.5f), high (1024, 0.0f), out (512, 0.0f);

    up.processUp (x.data(), high.data(), 512);
    up.processDown (high.data(), out.data(), 512);

    // Skip the filter start-up transient.
    MK_CHECK_NEAR (out[500], 0.5, 0.01);
}

MK_TEST (modulation_fx_is_bounded_and_audible)
{
    ModFxEngine mod;
    mod.prepare (kSr);

    ModFxParams p;
    p.chorusMix = 0.8f;
    p.chorusDepth = 0.7f;
    p.phaserMix = 0.7f;
    p.phaserFeedback = 0.8f;
    p.flangerMix = 0.7f;
    p.flangerFeedback = 0.8f;
    p.vibratoMix = 0.5f;

    const int n = 48000;
    std::vector<float> l ((size_t) n), r ((size_t) n), original ((size_t) n);

    for (int i = 0; i < n; ++i)
    {
        l[(size_t) i] = 0.5f * std::sin (kTwoPiF * 220.0f * (float) i / (float) kSr);
        r[(size_t) i] = l[(size_t) i];
        original[(size_t) i] = l[(size_t) i];
    }

    for (int offset = 0; offset < n; offset += 256)
        mod.process (l.data() + offset, r.data() + offset, std::min (256, n - offset), p);

    float peak = 0.0f;
    double difference = 0.0;

    for (int i = 0; i < n; ++i)
    {
        peak = std::max (peak, std::abs (l[(size_t) i]));
        difference += std::abs (l[(size_t) i] - original[(size_t) i]);
    }

    MK_CHECK (peak <= 2.0f);
    MK_CHECK (difference > 1.0);
}

MK_TEST (ladder_self_oscillates_at_maximum_resonance)
{
    LadderFilter filter;
    filter.prepare (kSr);
    filter.setParams (440.0f, 1.0f, 0.0f, 0);

    float peak = 0.0f;

    // A single impulse excites the resonant ladder; analog filters need that.
    for (int i = 0; i < 48000; ++i)
    {
        const float x = i == 0 ? 1.0f : 0.0f;
        const float y = filter.process (x);
        peak = std::max (peak, std::abs (y));

        if (i % 4800 == 0)
            MK_CHECK_FINITE (y);
    }

    MK_CHECK (peak > 0.05f);
    MK_CHECK (peak <= 1.5f);
}
