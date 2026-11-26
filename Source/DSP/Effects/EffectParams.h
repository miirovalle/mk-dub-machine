#pragma once

// Plain parameter bundles shared by the effect engines. The top level engine
// fills these from the parameter table once per control chunk; the effects never
// touch atomics, JUCE types or the parameter tree.

namespace mkdub
{

struct EchoParams
{
    float timeMs = 380.0f;      // already resolved from host tempo when synced
    float feedback = 0.62f;     // 0 .. 1.15
    float send = 0.38f;
    float returnLevel = 0.72f;
    float tone = 0.42f;         // 0 dark .. 1 bright
    float drive = 0.28f;
    int   mode = 0;             // 0 tape, 1 bbd, 2 ping-pong, 3 hybrid
    int   heads = 5;            // bitmask: 1 = head 1, 2 = head 2, 4 = head 3
    float headSpread = 0.62f;
    float tapeAge = 0.32f;
    float wowFlutter = 0.22f;
    float width = 0.70f;
    float dubDepth = 0.42f;
    bool  infinite = false;
    bool  freeze = false;
};

struct ReverbParams
{
    int   mode = 0;             // 0 spring, 1 plate, 2 shimmer
    float send = 0.22f;
    float returnLevel = 0.55f;
    float size = 0.62f;
    float damp = 0.48f;
    float preDelayMs = 18.0f;
    float shimmer = 0.20f;
    float width = 0.85f;
    float modAmount = 0.30f;
};

struct ModFxParams
{
    float chorusRate = 0.32f, chorusDepth = 0.42f, chorusMix = 0.0f;
    float phaserRate = 0.20f, phaserDepth = 0.62f, phaserFeedback = 0.45f, phaserMix = 0.0f;
    float flangerRate = 0.16f, flangerDepth = 0.50f, flangerFeedback = 0.38f, flangerMix = 0.0f;
    float vibratoRate = 5.2f, vibratoDepth = 0.35f, vibratoMix = 0.0f;
};

struct ColourParams
{
    float satDrive = 3.0f;      // dB
    int   satType = 0;          // tape, tube, transistor, fuzz
    float satMix = 0.22f;
    float crushBits = 16.0f;
    float crushRate = 48000.0f;
    float crushMix = 0.0f;
    float shiftHz = 0.0f;
    float shiftMix = 0.0f;
    float width = 1.0f;
    float bassMono = 0.0f;
};

struct MasterParams
{
    float gainDb = 0.0f;
    bool  killSwitch = false;
    bool  limiter = true;
    bool  oversample = false;
    float tune = 440.0f;
};

} // namespace mkdub
