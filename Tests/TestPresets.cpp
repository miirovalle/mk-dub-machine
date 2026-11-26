#include "TestHarness.h"

#include "DSP/DubEngine.h"
#include "DSP/Params.h"
#include "DSP/Presets.h"

#include <cmath>
#include <cstring>
#include <set>
#include <string>
#include <vector>

using namespace mkdub;

MK_TEST (parameter_table_is_consistent)
{
    std::set<std::string> ids;

    for (int i = 0; i < kNumParams; ++i)
    {
        const auto& info = paramInfo (i);

        MK_CHECK (info.id != nullptr && info.id[0] != '\0');
        MK_CHECK (info.name != nullptr && info.name[0] != '\0');
        MK_CHECK (info.maxValue > info.minValue);
        MK_CHECK (info.defaultValue >= info.minValue && info.defaultValue <= info.maxValue);
        MK_CHECK (info.skew > 0.0f);
        MK_CHECK (ids.insert (info.id).second);
    }
}

MK_TEST (every_parameter_round_trips_through_normalisation)
{
    for (int i = 0; i < kNumParams; ++i)
    {
        const auto& info = paramInfo (i);

        for (int step = 0; step <= 10; ++step)
        {
            const float norm = (float) step / 10.0f;
            const float value = normalisedToValue (info, norm);
            const float back = valueToNormalised (info, value);

            // The value must survive the round trip exactly. (Stepped parameters
            // are quantised, so their normalised position necessarily shifts a
            // fraction of a step - that is what stepping means.)
            MK_CHECK_NEAR (normalisedToValue (info, back), value, std::max (1.0e-3f, info.interval() * 0.001f));

            if (info.steps == 0)
                MK_CHECK_NEAR (back, norm, 0.02);

            if (info.steps > 0)
                MK_CHECK_NEAR ((value - info.minValue) / info.interval(),
                               std::round ((value - info.minValue) / info.interval()), 1.0e-3);
        }
    }
}

MK_TEST (every_parameter_formats_to_text)
{
    for (int i = 0; i < kNumParams; ++i)
    {
        const auto& info = paramInfo (i);
        const auto text = formatParamValue ((Param) i, info.defaultValue);
        MK_CHECK (! text.empty());
    }
}

MK_TEST (factory_presets_are_complete_and_in_range)
{
    MK_CHECK (getNumFactoryPresets() == 10);

    std::set<std::string> names;

    for (int i = 0; i < getNumFactoryPresets(); ++i)
    {
        const auto& preset = getFactoryPreset (i);

        MK_CHECK (preset.name != nullptr && preset.name[0] != '\0');
        MK_CHECK (preset.category != nullptr);
        MK_CHECK (preset.count > 8);
        MK_CHECK (names.insert (preset.name).second);

        std::vector<float> values ((size_t) kNumParams, 0.0f);
        applyFactoryPreset (i, values.data());

        for (int p = 0; p < kNumParams; ++p)
        {
            const auto& info = paramInfo (p);
            MK_CHECK (values[(size_t) p] >= info.minValue - 1.0e-4f);
            MK_CHECK (values[(size_t) p] <= info.maxValue + 1.0e-4f);
        }
    }
}

MK_TEST (factory_presets_are_distinct)
{
    std::vector<float> a ((size_t) kNumParams, 0.0f);
    std::vector<float> b ((size_t) kNumParams, 0.0f);

    applyFactoryPreset (0, a.data());

    for (int i = 1; i < getNumFactoryPresets(); ++i)
    {
        applyFactoryPreset (i, b.data());

        int differences = 0;

        for (int p = 0; p < kNumParams; ++p)
            if (std::abs (a[(size_t) p] - b[(size_t) p]) > 1.0e-6f)
                ++differences;

        MK_CHECK (differences > 8);
    }
}

MK_TEST (every_factory_preset_renders_audible_finite_audio)
{
    constexpr double sr = 48000.0;
    constexpr int block = 256;

    for (int index = 0; index < getNumFactoryPresets(); ++index)
    {
        std::vector<float> values ((size_t) kNumParams, 0.0f);
        applyFactoryPreset (index, values.data());

        DubEngine engine;
        engine.prepare (sr, block);

        std::vector<float> left (block), right (block);

        engine.noteOn (45, 0.95f, values.data());
        engine.noteOn (52, 0.85f, values.data());

        float peak = 0.0f;
        float rms = 0.0f;
        bool finite = true;
        double energy = 0.0;

        const int blocks = (int) (sr * 2.0 / block);

        for (int b = 0; b < blocks; ++b)
        {
            std::fill (left.begin(), left.end(), 0.0f);
            std::fill (right.begin(), right.end(), 0.0f);

            engine.process (left.data(), right.data(), block, values.data());

            for (int i = 0; i < block; ++i)
            {
                const float v = left[(size_t) i];
                finite = finite && std::isfinite (v);
                peak = std::max (peak, std::abs (v));
                energy += (double) v * v;
            }
        }

        rms = (float) std::sqrt (energy / (double) (blocks * block));

        MK_CHECK (finite);
        MK_CHECK (peak <= 1.0001f);
        MK_CHECK (rms > 0.0015f);
    }
}
