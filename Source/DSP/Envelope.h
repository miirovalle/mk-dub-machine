#pragma once

// Analog-modelled envelopes.
//
// The ADSR uses the classic "target ratio" exponential curve rather than a
// straight line, which is what gives real VCA/filter envelopes their snap: the
// attack charges quickly and then bends into its target, and decay/release fall
// with a long tail instead of hitting zero abruptly.

#include "MkCommon.h"

namespace mkdub
{

class AdsrEnvelope
{
public:
    enum class Stage { idle, attack, decay, sustain, release };

    void prepare (double sampleRate) noexcept
    {
        sr = std::max (1000.0, sampleRate);
        updateCoefficients();
    }

    void setParams (float attackSec, float decaySec, float sustainLevel, float releaseSec) noexcept
    {
        attack = clampf (attackSec, 0.0005f, 30.0f);
        decay = clampf (decaySec, 0.0005f, 30.0f);
        sustain = clampf (sustainLevel, 0.0f, 1.0f);
        release = clampf (releaseSec, 0.002f, 30.0f);
        updateCoefficients();
    }

    void reset() noexcept
    {
        level = 0.0f;
        stage = Stage::idle;
    }

    // `fromZero` retriggers with a click-free ramp; otherwise the current level
    // is kept so a legato note change does not restart the attack.
    void noteOn (bool fromZero = true) noexcept
    {
        if (fromZero)
            level = 0.0f;

        stage = Stage::attack;
    }

    void noteOff() noexcept
    {
        if (stage != Stage::idle)
            stage = Stage::release;
    }

    void quickRelease (float seconds = 0.01f) noexcept
    {
        release = clampf (seconds, 0.002f, 30.0f);
        updateCoefficients();
        noteOff();
    }

    void kill() noexcept
    {
        level = 0.0f;
        stage = Stage::idle;
    }

    float process() noexcept
    {
        switch (stage)
        {
            case Stage::idle:
                break;

            case Stage::attack:
                level = attackBase + level * attackCoeff;

                if (level >= 1.0f)
                {
                    level = 1.0f;
                    stage = Stage::decay;
                }
                break;

            case Stage::decay:
                level = decayBase + level * decayCoeff;

                if (level <= sustain)
                {
                    level = sustain;
                    stage = Stage::sustain;
                }
                break;

            case Stage::sustain:
                level = sustain;
                break;

            case Stage::release:
                level = releaseBase + level * releaseCoeff;

                if (level <= 1.0e-5f)
                {
                    level = 0.0f;
                    stage = Stage::idle;
                }
                break;
        }

        return level;
    }

    // Renders `numSamples` values into a buffer (used by the voice for speed).
    void render (float* dest, int numSamples) noexcept
    {
        for (int i = 0; i < numSamples; ++i)
            dest[i] = process();
    }

    bool isActive() const noexcept { return stage != Stage::idle; }
    bool isReleasing() const noexcept { return stage == Stage::release; }
    float getLevel() const noexcept { return level; }
    Stage getStage() const noexcept { return stage; }

private:
    void updateCoefficients() noexcept
    {
        attackCoeff = coefficientFor (attack, attackTargetRatio);
        attackBase = (1.0f + attackTargetRatio) * (1.0f - attackCoeff);
        decayCoeff = coefficientFor (decay, decayTargetRatio);
        decayBase = (sustain - decayTargetRatio) * (1.0f - decayCoeff);
        releaseCoeff = coefficientFor (release, releaseTargetRatio);
        releaseBase = -releaseTargetRatio * (1.0f - releaseCoeff);
    }

    float coefficientFor (float seconds, float targetRatio) const noexcept
    {
        const double samples = std::max (1.0, (double) seconds * sr);
        return (float) std::exp (-std::log ((1.0 + (double) targetRatio) / (double) targetRatio) / samples);
    }

    static constexpr float attackTargetRatio = 0.35f;
    static constexpr float decayTargetRatio = 0.0006f;
    static constexpr float releaseTargetRatio = 0.0006f;

    double sr = 48000.0;
    float attack = 0.005f, decay = 0.5f, sustain = 0.7f, release = 0.8f;
    float level = 0.0f;
    float attackCoeff = 0.9f, attackBase = 0.1f;
    float decayCoeff = 0.9f, decayBase = 0.0f;
    float releaseCoeff = 0.9f, releaseBase = 0.0f;
    Stage stage = Stage::idle;
};

// Peak-tracking envelope follower for the modulation matrix and the meter ballistics.
class EnvelopeFollower
{
public:
    void prepare (double sampleRate) noexcept
    {
        sr = std::max (1000.0, sampleRate);
        setTimes (0.005f, 0.18f);
    }

    void setTimes (float attackSec, float releaseSec) noexcept
    {
        attackCoeff = (float) (1.0 - std::exp (-1.0 / (std::max (1.0e-4f, attackSec) * sr)));
        releaseCoeff = (float) (1.0 - std::exp (-1.0 / (std::max (1.0e-4f, releaseSec) * sr)));
    }

    void reset() noexcept { value = 0.0f; }

    float process (float x) noexcept
    {
        const float rectified = std::abs (sanitise (x));
        const float coeff = rectified > value ? attackCoeff : releaseCoeff;
        value += coeff * (rectified - value);
        value = sanitise (value);
        return value;
    }

    float getValue() const noexcept { return value; }

private:
    double sr = 48000.0;
    float attackCoeff = 0.01f, releaseCoeff = 0.001f;
    float value = 0.0f;
};

} // namespace mkdub
