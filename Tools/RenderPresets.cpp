// Offline preset renderer. Renders every factory preset with a short musical
// phrase and writes a 16-bit stereo WAV next to the binary, printing peak/RMS and
// a rough spectral centroid so patches can be checked objectively.
//
// Usage: mkdub_render [output-directory]

#include "DSP/DubEngine.h"
#include "DSP/Presets.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace
{
    constexpr double kSr = 48000.0;
    constexpr int kBlock = 256;
    constexpr double kSeconds = 8.0;

    void writeWav (const std::string& path, const std::vector<float>& left,
                   const std::vector<float>& right)
    {
        const int frames = (int) left.size();
        const int dataBytes = frames * 2 * 2;

        std::FILE* file = std::fopen (path.c_str(), "wb");

        if (file == nullptr)
        {
            std::printf ("could not open %s\n", path.c_str());
            return;
        }

        auto write32 = [file] (uint32_t v)
        {
            const unsigned char bytes[4] = { (unsigned char) (v & 0xff), (unsigned char) ((v >> 8) & 0xff),
                                             (unsigned char) ((v >> 16) & 0xff), (unsigned char) ((v >> 24) & 0xff) };
            std::fwrite (bytes, 1, 4, file);
        };

        auto write16 = [file] (uint16_t v)
        {
            const unsigned char bytes[2] = { (unsigned char) (v & 0xff), (unsigned char) ((v >> 8) & 0xff) };
            std::fwrite (bytes, 1, 2, file);
        };

        std::fwrite ("RIFF", 1, 4, file);
        write32 ((uint32_t) (36 + dataBytes));
        std::fwrite ("WAVE", 1, 4, file);
        std::fwrite ("fmt ", 1, 4, file);
        write32 (16);
        write16 (1);            // PCM
        write16 (2);            // channels
        write32 ((uint32_t) kSr);
        write32 ((uint32_t) (kSr * 2 * 2));
        write16 (4);            // block align
        write16 (16);           // bits
        std::fwrite ("data", 1, 4, file);
        write32 ((uint32_t) dataBytes);

        for (int i = 0; i < frames; ++i)
        {
            for (int ch = 0; ch < 2; ++ch)
            {
                const float v = ch == 0 ? left[(size_t) i] : right[(size_t) i];
                const float clipped = v < -1.0f ? -1.0f : (v > 1.0f ? 1.0f : v);
                write16 ((uint16_t) (int16_t) std::lround (clipped * 32767.0f));
            }
        }

        std::fclose (file);
    }
} // namespace

int main (int argc, char** argv)
{
    const std::string outDir = argc > 1 ? argv[1] : "renders";

    std::printf ("%-30s %8s %8s %8s\n", "preset", "peak", "rms", "centroid");
    std::printf ("------------------------------------------------------\n");

    for (int preset = 0; preset < mkdub::getNumFactoryPresets(); ++preset)
    {
        std::vector<float> values ((size_t) mkdub::kNumParams, 0.0f);
        mkdub::applyFactoryPreset (preset, values.data());

        mkdub::DubEngine engine;
        engine.prepare (kSr, kBlock);
        engine.setTempo (120.0);

        const int totalFrames = (int) (kSr * kSeconds);
        std::vector<float> left ((size_t) totalFrames, 0.0f);
        std::vector<float> right ((size_t) totalFrames, 0.0f);

        // A short dub phrase: root, then a chord stab, then a rest so the
        // echoes and reverb tails are part of the render.
        engine.noteOn (38, 0.95f);
        engine.noteOn (45, 0.8f);
        engine.noteOn (52, 0.7f);

        for (int pos = 0; pos < totalFrames; pos += kBlock)
        {
            const int len = std::min (kBlock, totalFrames - pos);

            if (pos == (int) (kSr * 2.4))
                engine.noteOff (38);

            if (pos == (int) (kSr * 1.2))
            {
                engine.noteOff (45);
                engine.noteOff (52);
            }

            engine.process (left.data() + pos, right.data() + pos, len, values.data());
        }

        double sum = 0.0;
        float peak = 0.0f;

        for (int i = 1; i < totalFrames; ++i)
        {
            const float v = left[(size_t) i];
            peak = std::max (peak, std::abs (v));
            sum += (double) v * v;
        }

        // Crude spectral centroid from the zero-crossing rate: a useful sanity
        // check for "too dark" or "too bright" patches.
        int crossings = 0;

        for (int i = 1; i < totalFrames; ++i)
            if ((left[(size_t) i - 1] < 0.0f) != (left[(size_t) i] < 0.0f))
                ++crossings;

        const double centroid = (double) crossings * kSr / (2.0 * (double) totalFrames);
        const double rms = std::sqrt (sum / (double) std::max (1, totalFrames));

        char path[512];
        std::snprintf (path, sizeof (path), "%s/%02d-%s.wav", outDir.c_str(), preset,
                       mkdub::getFactoryPreset (preset).name);
        writeWav (path, left, right);

        std::printf ("%-30s %8.4f %8.4f %8.0f\n", mkdub::getFactoryPreset (preset).name,
                     peak, rms, centroid);
    }

    std::printf ("\nRendered to %s\n", outDir.c_str());
    return 0;
}
