#pragma once

// Polyphonic voice manager, mono/legato handling with glide, sustain pedal and
// the dub chord generator.
//
// The voice pool is a fixed array: no allocation ever happens on the audio
// thread, and the number of simultaneously sounding voices is capped by the
// Polyphony control so the same patch stays playable on an A10X iPad and on a
// desktop machine.

#include "Params.h"
#include "Voice.h"
#include "Wavetable.h"

namespace mkdub
{

struct SynthParams
{
    // oscillators / filter / envelopes (real units)
    VoiceSettings voice;

    // performance
    int polyMode = 0;        // 0 poly, 1 mono, 2 legato
    int polyphony = 8;
    float pitchBendSemis = 0.0f;

    // chord generator
    bool chordOn = false;
    int chordType = 0;
    int chordOctaves = 1;
    int chordInversion = 0;
    float chordStrum = 0.0f;   // 0..1
    float chordSpread = 0.0f;  // -1..1 pan spread

    // modulation reaching the voices for this block
    float pitchMod1Semis = 0.0f;
    float pitchMod2Semis = 0.0f;
    float cutoffModOct = 0.0f;
    float resonanceMod = 0.0f;
    float driveMod = 0.0f;
};

class SynthEngine
{
public:
    static constexpr int kMaxVoices = 12;
    static constexpr int kMaxChordNotes = 6;

    void prepare (double sampleRate, const WaveBank* bank);
    void reset();

    void noteOn (int midiNote, float velocity, const SynthParams& params);
    void noteOff (int midiNote, const SynthParams& params);
    void allNotesOff();
    void setSustainPedal (bool down, const SynthParams& params);

    void render (float* left, float* right, int numSamples, const SynthParams& params);

    int getActiveVoiceCount() const noexcept;
    float getVoiceLoad() const noexcept; // 0..1 average envelope level of the pool
    int getHeldNoteCount() const noexcept { return heldCount; }

private:
    struct HeldNote
    {
        int note = -1;
        float velocity = 0.8f;
    };

    struct PendingNote
    {
        int note = -1;
        float velocity = 0.8f;
        float pan = 0.0f;
        int delaySamples = 0;
    };

    struct NoteGroup
    {
        int root = -1;
        int notes[kMaxChordNotes] {};
        int count = 0;
        bool sustained = false;
    };

    static constexpr int kMaxHeld = 16;
    static constexpr int kMaxPending = 12;
    static constexpr int kMaxGroups = 8;

    void triggerRoot (int midiNote, float velocity, const SynthParams& params);
    void triggerSingle (int midiNote, float velocity, float pan, const SynthParams& params);
    void releaseRoot (int midiNote, const SynthParams& params);
    void releaseGroup (NoteGroup& group, const SynthParams& params);
    Voice* findVoiceToSteal();
    void fillVoiceSettings (VoiceSettings& out, const SynthParams& params) const;
    void buildChord (int rootNote, int chordType, int octaves, int inversion,
                     int* destNotes, int& count) const;
    void addHeld (int note, float velocity);
    void removeHeld (int note);
    int mostRecentHeldNote() const;

    double sr = 48000.0;
    const WaveBank* waveBank = nullptr;

    Voice voices[kMaxVoices];
    int activeLimit = 8;
    uint32_t orderCounter = 0;

    HeldNote held[kMaxHeld];
    int heldCount = 0;

    PendingNote pending[kMaxPending];
    int pendingCount = 0;

    NoteGroup groups[kMaxGroups];
    int groupCount = 0;

    bool sustainPedal = false;
    int monoNote = -1;
};

} // namespace mkdub
