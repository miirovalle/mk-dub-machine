// CPU benchmark for the audio engine.
//
// Renders a deliberately heavy patch (eight voices, four-way unison, every
// effect active) and reports the realtime factor for one core. That number is
// the budget check for the iPad A10X: the target is to stay comfortably above
// 3x realtime so a 256-sample buffer at 48 kHz never runs long.

#include "DSP/DubEngine.h"
#include "DSP/Presets.h"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <vector>

int main()
{
    constexpr double sr = 48000.0;
    constexpr int block = 64;
    constexpr double seconds = 10.0;

    std::vector<float> values ((size_t) mkdub::kNumParams, 0.0f);
    mkdub::applyFactoryPreset (6, values.data());   // Analog Chord Machine

    // Make it heavier than any factory preset.
    values[(size_t) mkdub::Param::polyphony] = 8.0f;
    values[(size_t) mkdub::Param::unisonVoices] = 4.0f;
    values[(size_t) mkdub::Param::chordOn] = 1.0f;
    values[(size_t) mkdub::Param::osc2Level] = 0.7f;
    values[(size_t) mkdub::Param::fmAmount] = 2.0f;
    values[(size_t) mkdub::Param::chorusMix] = 0.4f;
    values[(size_t) mkdub::Param::phaserMix] = 0.4f;
    values[(size_t) mkdub::Param::flangerMix] = 0.3f;
    values[(size_t) mkdub::Param::satMix] = 0.4f;
    values[(size_t) mkdub::Param::crushMix] = 0.3f;
    values[(size_t) mkdub::Param::shiftMix] = 0.3f;
    values[(size_t) mkdub::Param::echoSend] = 0.5f;
    values[(size_t) mkdub::Param::reverbSend] = 0.5f;
    values[(size_t) mkdub::Param::oversample] = 0.0f;

    mkdub::DubEngine engine;
    engine.prepare (sr, block);
    engine.setTempo (120.0);

    for (int note : { 36, 43, 48, 55, 60, 64, 67, 72 })
        engine.noteOn (note, 0.9f, values.data());

    std::vector<float> left ((size_t) block), right ((size_t) block);

    // Warm up caches and effect buffers.
    for (int i = 0; i < 200; ++i)
        engine.process (left.data(), right.data(), block, values.data());

    const auto start = std::chrono::steady_clock::now();
    const int blocks = (int) (seconds * sr / (double) block);

    for (int b = 0; b < blocks; ++b)
        engine.process (left.data(), right.data(), block, values.data());

    const auto end = std::chrono::steady_clock::now();
    const double elapsed = std::chrono::duration<double> (end - start).count();

    std::printf ("MK Dub Machine engine benchmark\n");
    std::printf ("===============================\n");
    std::printf ("patch      : 8 voices, 4x unison, chords, every effect active\n");
    std::printf ("block      : %d samples @ %.0f Hz\n", block, sr);
    std::printf ("audio      : %.1f s\n", seconds);
    std::printf ("wall clock : %.2f s\n", elapsed);
    std::printf ("realtime   : %.1fx (one core)\n", seconds / elapsed);
    std::printf ("core usage : %.1f%%\n", 100.0 * elapsed / seconds);
    return 0;
}
