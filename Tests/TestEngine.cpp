#include "TestHarness.h"

#include "DSP/DubEngine.h"
#include "DSP/Presets.h"
#include "DSP/SynthEngine.h"
#include "DSP/Wavetable.h"

#include <algorithm>
#include <cmath>
#include <vector>

using namespace mkdub;

namespace
{
    constexpr double kSampleRate = 48000.0;
    constexpr int kBlock = 256;

    struct Params
    {
        std::vector<float> v = std::vector<float> (kNumParams);

        Params()
        {
            for (int i = 0; i < kNumParams; ++i)
                v[(size_t) i] = paramInfo (i).defaultValue;
        }

        Params& set (Param p, float value)
        {
            v[(size_t) p] = value;
            return *this;
        }
    };

    struct Runner
    {
        DubEngine engine;
        std::vector<float> left, right;
        const float* values;

        explicit Runner (const float* p) : left (kBlock, 0.0f), right (kBlock, 0.0f), values (p)
        {
            engine.prepare (kSampleRate, kBlock);
        }

        float render (double seconds, float* peakOut = nullptr, float* rmsOut = nullptr)
        {
            const int blocks = (int) std::lround (seconds * kSampleRate / (double) kBlock);
            float peak = 0.0f;
            double sum = 0.0;
            long count = 0;

            for (int b = 0; b < blocks; ++b)
            {
                std::fill (left.begin(), left.end(), 0.0f);
                std::fill (right.begin(), right.end(), 0.0f);
                engine.process (left.data(), right.data(), kBlock, values);

                for (int i = 0; i < kBlock; ++i)
                {
                    peak = std::max (peak, std::max (std::abs (left[(size_t) i]),
                                                     std::abs (right[(size_t) i])));
                    sum += (double) left[(size_t) i] * left[(size_t) i];
                    ++count;
                }
            }

            if (peakOut != nullptr) *peakOut = peak;
            if (rmsOut != nullptr) *rmsOut = (float) std::sqrt (sum / (double) std::max (1L, count));
            return peak;
        }
    };
} // namespace

MK_TEST (wavetable_fits_ipad_ram_budget_and_is_normalised)
{
    WaveBank bank;
    bank.initialise();

    MK_CHECK (bank.isInitialised());
    MK_CHECK (bank.memoryBytes() < 200 * 1024);

    for (int t = 0; t < WaveBank::kTables; ++t)
    {
        for (int m = 0; m < WaveBank::kMips; ++m)
        {
            const float* table = bank.table (t, m);
            const int size = WaveBank::sizeForMip (m);

            for (int i = 0; i < size; ++i)
                MK_CHECK (std::abs (table[i]) <= 1.0001f);
        }
    }

    // Mip selection must follow the harmonic limit: at a quarter of Nyquist only
    // two harmonics fit, so the oscillator must land on the small tables.
    MK_CHECK (bank.mipFor (1.0f / 44100.0f) == 0);
    MK_CHECK (bank.mipFor (0.25f) >= WaveBank::kMips - 2);
}

MK_TEST (engine_produces_sound_and_stays_bounded)
{
    Params p;
    Runner runner (p.v.data());

    runner.engine.noteOn (48, 0.9f, p.v.data());

    float peak = 0.0f, rms = 0.0f;
    runner.render (0.5, &peak, &rms);

    MK_CHECK (rms > 0.002f);
    MK_CHECK (peak > 0.01f);
    MK_CHECK (peak <= 1.0001f);
    MK_CHECK_FINITE (peak);
}

MK_TEST (release_falls_to_silence)
{
    Params p;
    p.set (Param::echoSend, 0.0f)
     .set (Param::echoReturn, 0.0f)
     .set (Param::reverbSend, 0.0f)
     .set (Param::reverbReturn, 0.0f)
     .set (Param::ampEnvR, 0.25f);

    Runner runner (p.v.data());
    runner.engine.noteOn (57, 0.8f, p.v.data());
    runner.render (0.3);

    float sustained = 0.0f;
    runner.render (0.1, &sustained);
    MK_CHECK (sustained > 0.01f);

    runner.engine.noteOff (57, p.v.data());
    runner.render (1.2);

    float peak = 0.0f;
    runner.render (0.2, &peak);
    MK_CHECK (peak < sustained * 0.001f);
}

MK_TEST (silence_in_gives_bit_exact_silence)
{
    Params p;
    Runner runner (p.v.data());

    float peak = 0.0f;
    runner.render (0.4, &peak);
    MK_CHECK (peak == 0.0f);
}

MK_TEST (max_resonance_and_drive_stay_stable)
{
    Params p;
    p.set (Param::resonance, 1.0f)
     .set (Param::filterDrive, 24.0f)
     .set (Param::cutoff, 1200.0f)
     .set (Param::unisonVoices, 4.0f)
     .set (Param::osc2Level, 1.0f);

    Runner runner (p.v.data());
    runner.engine.noteOn (36, 1.0f, p.v.data());

    float peak = 0.0f;
    runner.render (2.0, &peak);

    MK_CHECK (peak <= 1.0001f);
    MK_CHECK (runner.engine.getActiveVoices() >= 1);
}

MK_TEST (polyphony_limit_is_respected)
{
    Params p;
    p.set (Param::polyphony, 3.0f).set (Param::chordOn, 0.0f);

    Runner runner (p.v.data());

    for (int n = 40; n < 52; ++n)
        runner.engine.noteOn (n, 0.8f, p.v.data());

    runner.render (0.1);

    MK_CHECK (runner.engine.getActiveVoices() <= 3);
}

MK_TEST (chord_generator_stacks_voices)
{
    Params p;
    p.set (Param::polyphony, 8.0f)
     .set (Param::chordOn, 1.0f)
     .set (Param::chordType, 0.0f)
     .set (Param::chordOctaves, 0.0f)
     .set (Param::chordStrum, 0.0f);

    Runner runner (p.v.data());
    runner.engine.noteOn (48, 0.9f, p.v.data());
    runner.render (0.05);

    MK_CHECK (runner.engine.getActiveVoices() >= 3);
}

MK_TEST (kill_switch_mutes_the_source)
{
    Params p;
    p.set (Param::echoSend, 0.0f)
     .set (Param::echoReturn, 0.0f)
     .set (Param::reverbSend, 0.0f)
     .set (Param::reverbReturn, 0.0f);

    Runner runner (p.v.data());
    runner.engine.noteOn (48, 1.0f, p.v.data());
    runner.render (0.2);

    float before = 0.0f;
    runner.render (0.1, &before);
    MK_CHECK (before > 0.01f);

    p.set (Param::killSwitch, 1.0f);

    // Let the click-free kill ramp finish before measuring.
    runner.render (0.1);

    float after = 0.0f;
    runner.render (0.2, &after);
    MK_CHECK (after < before * 0.02f);
}

MK_TEST (freeze_keeps_the_echo_running)
{
    Params p;
    p.set (Param::echoSend, 0.6f)
     .set (Param::echoFeedback, 0.9f)
     .set (Param::echoReturn, 1.0f)
     .set (Param::reverbSend, 0.0f)
     .set (Param::echoTime, 200.0f);

    Runner runner (p.v.data());
    runner.engine.noteOn (48, 1.0f, p.v.data());
    runner.render (0.6);
    runner.engine.noteOff (48, p.v.data());
    runner.render (0.9);

    p.set (Param::freeze, 1.0f).set (Param::killSwitch, 1.0f);

    float peak = 0.0f;
    runner.render (1.2, &peak);
    MK_CHECK (peak > 0.0005f);
    MK_CHECK (peak <= 1.0001f);
}

MK_TEST (mono_mode_glides_without_artefacts)
{
    Params p;
    p.set (Param::polyMode, 1.0f).set (Param::glideTime, 0.2f);

    Runner runner (p.v.data());
    runner.engine.noteOn (40, 0.9f, p.v.data());
    runner.render (0.1);
    runner.engine.noteOn (52, 0.9f, p.v.data());
    runner.render (0.2);

    MK_CHECK (runner.engine.getActiveVoices() <= 1);

    float peak = 0.0f;
    runner.render (0.2, &peak);
    MK_CHECK (peak > 0.005f);
    MK_CHECK (peak <= 1.0001f);
}
