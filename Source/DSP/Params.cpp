#include "Params.h"

#include <cstdio>
#include <cstring>

namespace mkdub
{

namespace
{
    const ParamInfo kParamTable[] =
    {
#define MKDUB_INFO_ENTRY(name, id, label, mn, mx, df, sk, st, suf, grp) \
        { id, label, mn, mx, df, sk, st, suf, grp },
        MKDUB_PARAM_LIST (MKDUB_INFO_ENTRY)
#undef MKDUB_INFO_ENTRY
    };

    static_assert (sizeof (kParamTable) / sizeof (ParamInfo) == (size_t) kNumParams,
                   "Parameter table out of sync with Param enum");

    std::string withUnit (const char* fmt, double value, const char* suffix)
    {
        char buffer[64];
        std::snprintf (buffer, sizeof (buffer), fmt, value);

        std::string s (buffer);

        if (suffix != nullptr && suffix[0] != '\0')
        {
            s += ' ';
            s += suffix;
        }

        return s;
    }

} // namespace

const char* const kFilterTypeNames[6] = { "LP 24", "LP 12", "BP 12", "HP 12", "BP 24", "HP 24" };
const char* const kPolyModeNames[3]     = { "Poly", "Mono", "Legato" };
const char* const kChordTypeNames[8]    = { "Min 7", "Min 9", "Maj 7", "Sus 2", "Sus 4", "Min Triad", "Add 9", "Dim" };
const char* const kEchoModeNames[4]     = { "Tape", "BBD", "Ping Pong", "Hybrid" };
const char* const kReverbModeNames[3]   = { "Spring", "Plate", "Shimmer" };
const char* const kSatTypeNames[4]      = { "Tape", "Tube", "Transistor", "Fuzz" };
const char* const kLfoShapeNames[6]     = { "Sine", "Tri", "Saw Up", "Saw Down", "Square", "S&H" };
const char* const kDubFilterModeNames[3] = { "Low Pass", "High Pass", "Band Pass" };

const char* const kModSourceNames[11] =
{
    "Off", "LFO 1", "LFO 2", "LFO 3", "Random", "Env Follow",
    "Mod Wheel", "Aftertouch", "Velocity", "Key Track", "Pitch Bend"
};

const char* const kModDestNames[18] =
{
    "Off", "Cutoff", "Resonance", "Pitch 1", "Pitch 2", "FM Index",
    "Level 1", "Level 2", "Pulse Width", "Amp Level", "Pan",
    "Echo Time", "Echo Feedback", "Echo Tone", "Reverb Mix", "Phaser Rate",
    "Stereo Width", "Filter Drive"
};

const char* const kDivisionNames[12] =
{
    "1/32", "1/16T", "1/16", "1/8T", "1/16D", "1/8",
    "1/4T", "1/8D", "1/4", "1/2T", "1/4D", "1/2"
};

const double kDivisionBeats[12] =
{
    0.125, 1.0 / 6.0, 0.25, 1.0 / 3.0, 0.375, 0.5,
    2.0 / 3.0, 0.75, 1.0, 4.0 / 3.0, 1.5, 2.0
};

const ParamInfo& paramInfo (int index) noexcept
{
    return kParamTable[clampi (index, 0, kNumParams - 1)];
}

const ParamInfo& paramInfo (Param p) noexcept
{
    return paramInfo ((int) p);
}

int paramIndexOfId (const char* id) noexcept
{
    if (id == nullptr)
        return -1;

    for (int i = 0; i < kNumParams; ++i)
        if (std::strcmp (kParamTable[i].id, id) == 0)
            return i;

    return -1;
}

float normalisedToValue (const ParamInfo& info, float norm) noexcept
{
    norm = clampf (norm, 0.0f, 1.0f);

    const float range = info.maxValue - info.minValue;
    float value;

    if (info.skew == 1.0f)
        value = info.minValue + range * norm;
    else
        value = info.minValue + range * std::pow (norm, info.skew);

    if (info.steps > 0)
    {
        const float interval = info.interval();
        value = info.minValue + std::round ((value - info.minValue) / interval) * interval;
    }

    return clampf (value, info.minValue, info.maxValue);
}

float valueToNormalised (const ParamInfo& info, float value) noexcept
{
    const float range = info.maxValue - info.minValue;

    if (range <= 0.0f)
        return 0.0f;

    const float proportion = clampf ((value - info.minValue) / range, 0.0f, 1.0f);

    if (info.skew == 1.0f)
        return proportion;

    return std::pow (proportion, 1.0f / info.skew);
}

int numOptions (Param p) noexcept
{
    switch (p)
    {
        case Param::filterType:      return 6;
        case Param::polyMode:        return 3;
        case Param::chordType:       return 8;
        case Param::echoMode:        return 4;
        case Param::reverbMode:      return 3;
        case Param::satType:         return 4;
        case Param::lfo1Shape:
        case Param::lfo2Shape:
        case Param::lfo3Shape:       return 6;
        case Param::dubFilterMode:   return 3;
        case Param::echoDiv:
        case Param::lfo1Div:
        case Param::lfo2Div:
        case Param::lfo3Div:         return 12;
        case Param::matrixSrc1: case Param::matrixSrc2: case Param::matrixSrc3:
        case Param::matrixSrc4: case Param::matrixSrc5: case Param::matrixSrc6:
            return 11;
        case Param::matrixDst1: case Param::matrixDst2: case Param::matrixDst3:
        case Param::matrixDst4: case Param::matrixDst5: case Param::matrixDst6:
            return 18;
        default:                     return 0;
    }
}

const char* optionName (Param p, int index) noexcept
{
    const int n = numOptions (p);

    if (n == 0)
        return nullptr;

    index = clampi (index, 0, n - 1);

    switch (p)
    {
        case Param::filterType:    return kFilterTypeNames[index];
        case Param::polyMode:      return kPolyModeNames[index];
        case Param::chordType:     return kChordTypeNames[index];
        case Param::echoMode:      return kEchoModeNames[index];
        case Param::reverbMode:    return kReverbModeNames[index];
        case Param::satType:       return kSatTypeNames[index];
        case Param::lfo1Shape:
        case Param::lfo2Shape:
        case Param::lfo3Shape:     return kLfoShapeNames[index];
        case Param::dubFilterMode: return kDubFilterModeNames[index];
        case Param::echoDiv:
        case Param::lfo1Div:
        case Param::lfo2Div:
        case Param::lfo3Div:       return kDivisionNames[index];
        case Param::matrixSrc1: case Param::matrixSrc2: case Param::matrixSrc3:
        case Param::matrixSrc4: case Param::matrixSrc5: case Param::matrixSrc6:
            return kModSourceNames[index];
        case Param::matrixDst1: case Param::matrixDst2: case Param::matrixDst3:
        case Param::matrixDst4: case Param::matrixDst5: case Param::matrixDst6:
            return kModDestNames[index];
        default:                   return nullptr;
    }
}

int currentOption (Param p, float value) noexcept
{
    const int n = numOptions (p);

    if (n == 0)
        return 0;

    return clampi ((int) std::lround (value), 0, n - 1);
}

std::string formatParamValue (Param p, float value)
{
    const auto& info = paramInfo (p);
    const char* suffix = info.suffix;

    switch (p)
    {
        case Param::filterType:
        case Param::polyMode:
        case Param::chordType:
        case Param::echoMode:
        case Param::reverbMode:
        case Param::satType:
        case Param::lfo1Shape:
        case Param::lfo2Shape:
        case Param::lfo3Shape:
        case Param::dubFilterMode:
        case Param::echoDiv:
        case Param::lfo1Div:
        case Param::lfo2Div:
        case Param::lfo3Div:
        case Param::matrixSrc1: case Param::matrixSrc2: case Param::matrixSrc3:
        case Param::matrixSrc4: case Param::matrixSrc5: case Param::matrixSrc6:
        case Param::matrixDst1: case Param::matrixDst2: case Param::matrixDst3:
        case Param::matrixDst4: case Param::matrixDst5: case Param::matrixDst6:
        {
            const char* name = optionName (p, currentOption (p, value));
            return name != nullptr ? std::string (name) : std::string ("-");
        }

        case Param::echoHeads:
        {
            const int mask = clampi ((int) std::lround (value), 1, 7);

            if (mask == 7)
                return "1 . 2 . 3";

            std::string s;

            for (int i = 0; i < 3; ++i)
                if ((mask & (1 << i)) != 0)
                    s += (s.empty() ? "" : " "), s += (char) ('1' + i);

            return s;
        }

        case Param::osc1Wave:
        case Param::osc2Wave:
        {
            static const char* const waveNames[5] = { "Sine", "Triangle", "Saw", "Pulse", "Organ" };
            return waveNames[clampi ((int) std::lround (clampf (value, 0.0f, 1.0f) * 4.0f), 0, 4)];
        }

        case Param::osc1Oct: case Param::osc2Oct: case Param::subOct:
        case Param::osc1Semi: case Param::osc2Semi:
        case Param::transpose: case Param::pitchBendRange:
            return withUnit ("%+.0f", value, suffix);

        case Param::ampEnvA: case Param::ampEnvD: case Param::ampEnvS: case Param::ampEnvR:
        case Param::filterEnvA: case Param::filterEnvD: case Param::filterEnvS: case Param::filterEnvR:
        {
            if (p == Param::ampEnvS || p == Param::filterEnvS)
                return withUnit ("%.0f", value * 100.0, "%");

            if (value < 1.0f)
                return withUnit ("%.0f", value * 1000.0, "ms");

            return withUnit ("%.2f", value, "s");
        }

        case Param::cutoff:
        case Param::dubFilterCutoff:
        case Param::crushRate:
        case Param::chorusRate:
        case Param::phaserRate:
        case Param::flangerRate:
        case Param::vibratoRate:
        case Param::lfo1Rate:
        case Param::lfo2Rate:
        case Param::lfo3Rate:
        case Param::randomRate:
        case Param::dubFilterRate:
        case Param::shiftHz:
        case Param::masterTune:
            if (p == Param::shiftHz)
                return withUnit ("%+.1f", value, "Hz");

            if (value >= 1000.0f)
                return withUnit ("%.2f", value / 1000.0, "kHz");

            return withUnit ("%.1f", value, suffix);

        case Param::masterGain:
        case Param::satDrive:
        case Param::filterDrive:
            return withUnit ("%+.1f", value, "dB");

        case Param::stereoWidth:
            return withUnit ("%.2f", value, "x");

        case Param::echoTime:
        case Param::reverbPreDelay:
            return withUnit ("%.0f", value, "ms");

        case Param::killSwitch:
        case Param::freeze:
        case Param::infiniteEcho:
        case Param::limiterOn:
        case Param::oversample:
        case Param::echoSync:
        case Param::chordOn:
        case Param::lfo1Sync:
        case Param::lfo2Sync:
        case Param::lfo3Sync:
            return value > 0.5f ? std::string ("On") : std::string ("Off");

        case Param::matrixAmt1: case Param::matrixAmt2: case Param::matrixAmt3:
        case Param::matrixAmt4: case Param::matrixAmt5: case Param::matrixAmt6:
        case Param::envAmount:
        case Param::chordSpread:
            return withUnit ("%+.0f", value * 100.0, "%");

        default:
            break;
    }

    if (suffix != nullptr && std::strcmp (suffix, "") != 0)
        return withUnit ("%.2f", value, suffix);

    // Unitless 0..1 controls read as percentages, everything else as a number.
    if (info.minValue == 0.0f && info.maxValue == 1.0f)
        return withUnit ("%.0f", value * 100.0, "%");

    if (info.steps > 0)
        return withUnit ("%.0f", value, "");

    return withUnit ("%.2f", value, "");
}

} // namespace mkdub
