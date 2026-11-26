#include "Voice.h"

namespace mkdub
{

void Voice::prepare (double sampleRate, const WaveBank* bank)
{
    sr = std::max (8000.0, sampleRate);
    waveBank = bank;

    filter.prepare (sr);
    sideFilter.setCutoff (sr, 18000.0);
    filterEnv.prepare (sr);
    ampEnv.prepare (sr);
    noiseTilt.setCutoff (sr, 4000.0);

    sineTable = bank != nullptr ? bank->table (WaveBank::sine, WaveBank::kMips - 1) : nullptr;
    sineSize = WaveBank::sizeForMip (WaveBank::kMips - 1);

    reset();
}

void Voice::reset()
{
    for (auto& o : oscs)
    {
        o.phase1 = 0.0;
        o.phase2 = 0.0;
        o.subPhase = 0.0;
        o.driftState = 0.0f;
    }

    filter.reset();
    sideFilter.reset (0.0f);
    filterEnv.reset();
    ampEnv.reset();
    noiseTilt.reset();
    lastFilterEnv = -1.0f;
    filterCountdown = 0;
    noiseState = 0.0f;
}

float Voice::noteToHz (double midiNoteValue, double tune) const noexcept
{
    return (float) (tune * std::exp2 ((midiNoteValue - 69.0) / 12.0));
}

void Voice::startNote (int midiNote, float vel, bool retrigger, const VoiceSettings& settings,
                       uint32_t seed, double startNoteOffset)
{
    if (midiNote == note && ampEnv.isActive() && retrigger && settings.glideTime <= 0.0005f)
    {
        // Same key retriggered while still sounding: keep the oscillator phases
        // and restart the envelopes, which is what an analog synth does.
        velocity = clampf (vel, 0.01f, 1.0f);
        targetNote = (double) midiNote + startNoteOffset;
        glideNote = targetNote;
        filterEnv.setParams (settings.fAttack, settings.fDecay, settings.fSustain, settings.fRelease);
        ampEnv.setParams (settings.aAttack, settings.aDecay, settings.aSustain, settings.aRelease);
        filterEnv.noteOn (false);
        ampEnv.noteOn (false);
        return;
    }

    note = midiNote;
    velocity = clampf (vel, 0.01f, 1.0f);
    targetNote = (double) midiNote + startNoteOffset;
    glideNote = targetNote;

    noiseRng.seed (seed * 2654435761u + 0x9e3779b9u);
    driftRng.seed (seed * 40503u + 0x51ed270bu);

    unisonCount = clampi (settings.unisonVoices, 1, kMaxUnison);
    unisonNorm = 1.0f / std::sqrt ((float) unisonCount);

    for (int u = 0; u < kMaxUnison; ++u)
    {
        auto& o = oscs[u];

        // Free-running start phases: identical phases on every note make unison
        // attacks cancel and sound static.
        o.phase1 = (double) noiseRng.nextUnipolar();
        o.phase2 = (double) noiseRng.nextUnipolar();
        o.subPhase = 0.0;
        o.driftState = noiseRng.nextBipolar() * settings.drift;

        const float position = unisonCount > 1
                             ? ((float) u / (float) (unisonCount - 1)) * 2.0f - 1.0f
                             : 0.0f;

        o.centOffset = position * settings.unisonDetune;

        // Equal-power pan for the unison spread.
        const float angle = (position * settings.unisonSpread * 0.5f + 0.5f) * kPiF * 0.5f;
        o.panL = std::cos (angle) * 1.41421356f * 0.70710678f;
        o.panR = std::sin (angle) * 1.41421356f * 0.70710678f;
    }

    filterEnv.setParams (settings.fAttack, settings.fDecay, settings.fSustain, settings.fRelease);
    ampEnv.setParams (settings.aAttack, settings.aDecay, settings.aSustain, settings.aRelease);

    filterEnv.reset();
    ampEnv.reset();
    // Start from the current level instead of forcing zero: a stolen voice then
    // crossfades into the new note instead of clicking.
    filterEnv.noteOn (false);
    ampEnv.noteOn (false);

    filter.reset();
    sideFilter.reset (0.0f);
    lastFilterEnv = -1.0f;
    filterCountdown = 0;

    updateBlock (settings, 1);
    updateFilter (0.0f, settings);
}

void Voice::steerToNote (int midiNote, bool retrigger, const VoiceSettings& settings)
{
    note = midiNote;
    targetNote = (double) midiNote;

    if (retrigger)
    {
        filterEnv.setParams (settings.fAttack, settings.fDecay, settings.fSustain, settings.fRelease);
        ampEnv.setParams (settings.aAttack, settings.aDecay, settings.aSustain, settings.aRelease);
        filterEnv.noteOn (false);
        ampEnv.noteOn (false);
    }
}

void Voice::stopNote()
{
    filterEnv.noteOff();
    ampEnv.noteOff();
}

void Voice::quickFade (float seconds)
{
    filterEnv.quickRelease (seconds);
    ampEnv.quickRelease (seconds);
}

void Voice::kill()
{
    filterEnv.kill();
    ampEnv.kill();
    filter.reset();
    sideFilter.reset (0.0f);
    noiseTilt.reset();
}

void Voice::updateBlock (const VoiceSettings& settings, int numSamples)
{
    level1 = settings.osc1Level;
    level2 = settings.osc2Level;
    levelSub = settings.subLevel;
    ringAmount = settings.ringMod;
    noiseLevel = settings.noiseLevel;
    pulseWidth1 = settings.osc1Pw;
    fmIndex = settings.fmAmount * 0.08f;

    if (settings.glideTime > 0.0005f)
    {
        const double samples = (double) settings.glideTime * sr;
        glideCoeff = (float) (1.0 - std::exp (-(double) numSamples / std::max (1.0, samples)));
    }
    else
    {
        glideCoeff = 1.0f;
    }

    glideNote += ((double) targetNote - glideNote) * (double) glideCoeff;

    const float velGain = 1.0f - settings.velSens + settings.velSens * velocity;
    ampGain = 0.47f * velGain * unisonNorm * settings.gainTrim;

    const double base = glideNote + (double) settings.pitchBendSemis;
    const float driftCents = settings.drift * 9.0f;

    for (int u = 0; u < unisonCount; ++u)
    {
        auto& o = oscs[u];

        o.driftState = clampf (o.driftState + driftRng.nextBipolar() * 0.05f, -1.0f, 1.0f);

        const double drift = (double) o.driftState * (double) driftCents;
        const double cents1 = (double) settings.osc1Fine + (double) o.centOffset + drift;
        const double cents2 = (double) settings.osc2Fine + (double) o.centOffset * 1.1 + drift;

        const double note1 = base + (double) settings.osc1Oct * 12.0 + (double) settings.osc1Semi
                           + (double) settings.pitchMod1Semis + cents1 / 100.0;
        const double note2 = base + (double) settings.osc2Oct * 12.0 + (double) settings.osc2Semi
                           + (double) settings.pitchMod2Semis + cents2 / 100.0;
        const double noteSub = base + (double) settings.subOct * 12.0
                             + (double) settings.pitchMod1Semis;

        o.inc1 = (float) (noteToHz (note1, settings.masterTune) / sr);
        o.inc2 = (float) (noteToHz (note2, settings.masterTune) / sr);
        o.incSub = (float) (noteToHz (noteSub, settings.masterTune) / sr);
    }

    morph1 = waveBank->morph (settings.osc1Wave, waveBank->mipFor (oscs[0].inc1));
    morph2 = waveBank->morph (settings.osc2Wave, waveBank->mipFor (oscs[0].inc2));

    // 250 Hz (dark, tape-like) .. 18 kHz (bright, fizzy).
    noiseTilt.setCutoff (sr, 250.0 * std::exp2 (settings.noiseColor * 6.2f));
}

void Voice::updateFilter (float envValue, const VoiceSettings& settings)
{
    const float keyOct = settings.keyTrack * ((float) note - 60.0f) / 12.0f;
    const float octaves = keyOct + settings.envAmount * 7.0f * envValue + settings.cutoffModOct;

    float cutoff = settings.cutoff * std::exp2 (clampf (octaves, -12.0f, 12.0f));
    cutoff = clampf (cutoff, 18.0f, (float) (sr * 0.45));

    const float res = clampf (settings.resonance + settings.resonanceMod, 0.0f, 1.0f);
    const float drive = clampf (settings.filterDrive + settings.driveMod, 0.0f, 36.0f);

    filter.setParams (cutoff, res, drive, settings.filterType);

    // Tracking the side path with the cutoff keeps the wide unison image from
    // sounding detached from the filtered core.
    sideFilter.setCutoff (sr, std::min (cutoff * 1.6f, (float) (sr * 0.45)));
    lastFilterEnv = envValue;
}

void Voice::renderAdd (float* left, float* right, int numSamples, const VoiceSettings& settings)
{
    if (! ampEnv.isActive() || waveBank == nullptr || ! waveBank->isInitialised())
        return;

    updateBlock (settings, numSamples);

    const float g = ampGain;

    for (int i = 0; i < numSamples; ++i)
    {
        float mL = 0.0f, mR = 0.0f;
        float sum1 = 0.0f, sum2 = 0.0f;

        for (int u = 0; u < unisonCount; ++u)
        {
            auto& o = oscs[u];

            const float s1 = WaveBank::sampleMorph (morph1, o.phase1, pulseWidth1);

            double phase2 = o.phase2;

            if (fmIndex > 0.0f)
            {
                // FM can push the phase negative; wrap in both directions, which
                // a plain ">= 1" test would miss.
                phase2 += (double) (fmIndex * s1);
                phase2 -= std::floor (phase2);
            }

            const float s2 = WaveBank::sampleMorph (morph2, phase2, 0.5f);
            const float sb = sineTable != nullptr ? WaveBank::sample (sineTable, sineSize, o.subPhase)
                                                 : 0.0f;

            const float a = s1 * level1;
            const float b = s2 * level2;
            sum1 += a;
            sum2 += b;

            const float v = a + b + sb * levelSub;

            mL += v * o.panL;
            mR += v * o.panR;

            o.phase1 += o.inc1;
            if (o.phase1 >= 1.0) o.phase1 -= 1.0;
            o.phase2 += o.inc2;
            if (o.phase2 >= 1.0) o.phase2 -= 1.0;
            o.subPhase += o.incSub;
            if (o.subPhase >= 1.0) o.subPhase -= 1.0;
        }

        const float extra = (ringAmount > 0.0f ? sum1 * sum2 * ringAmount * 1.2f : 0.0f);

        float mid = 0.5f * (mL + mR) * unisonNorm * 1.4f + extra;
        float side = 0.5f * (mL - mR) * unisonNorm * 1.4f;

        if (noiseLevel > 0.0f)
        {
            noiseState = noiseTilt.process (noiseRng.nextBipolar());
            mid += noiseState * noiseLevel * 1.4f;
        }

        const float env = filterEnv.process();

        if (--filterCountdown <= 0 || std::abs (env - lastFilterEnv) > 0.004f)
        {
            filterCountdown = 16;
            updateFilter (env, settings);
        }

        const float core = filter.process (mid);
        const float wide = sideFilter.process (side);
        const float amp = ampEnv.process() * g;

        left[i] += (core + wide) * amp * settings.panL;
        right[i] += (core - wide) * amp * settings.panR;
    }
}

} // namespace mkdub
