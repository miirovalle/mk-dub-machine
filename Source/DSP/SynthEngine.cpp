#include "SynthEngine.h"

namespace mkdub
{

namespace
{
    // Intervals in semitones for every chord type, padded with -1 terminators.
    const int8_t kChordIntervals[8][6] =
    {
        { 0, 3, 7, 10, -1, -1 },   // Min 7
        { 0, 3, 7, 10, 14, -1 },   // Min 9
        { 0, 4, 7, 11, -1, -1 },   // Maj 7
        { 0, 2, 7, 12, -1, -1 },   // Sus 2
        { 0, 5, 7, 12, -1, -1 },   // Sus 4
        { 0, 3, 7, -1, -1, -1 },   // Min triad
        { 0, 4, 7, 14, -1, -1 },   // Add 9
        { 0, 3, 6, 9, -1, -1 }     // Dim
    };
} // namespace

void SynthEngine::prepare (double sampleRate, const WaveBank* bank)
{
    sr = std::max (8000.0, sampleRate);
    waveBank = bank;

    for (auto& v : voices)
        v.prepare (sr, bank);

    reset();
}

void SynthEngine::reset()
{
    for (auto& v : voices)
        v.reset();

    heldCount = 0;
    pendingCount = 0;
    groupCount = 0;
    sustainPedal = false;
    monoNote = -1;
    orderCounter = 0;

    for (auto& g : groups)
        g = NoteGroup();

    for (auto& p : pending)
        p = PendingNote();
}

void SynthEngine::addHeld (int note, float velocity)
{
    for (int i = 0; i < heldCount; ++i)
        if (held[i].note == note)
        {
            held[i].velocity = velocity;
            return;
        }

    if (heldCount >= kMaxHeld)
    {
        // Drop the oldest entry rather than losing the new note.
        for (int i = 1; i < kMaxHeld; ++i)
            held[i - 1] = held[i];
        --heldCount;
    }

    held[heldCount].note = note;
    held[heldCount].velocity = velocity;
    ++heldCount;
}

void SynthEngine::removeHeld (int note)
{
    for (int i = 0; i < heldCount; ++i)
        if (held[i].note == note)
        {
            for (int j = i + 1; j < heldCount; ++j)
                held[j - 1] = held[j];
            --heldCount;
            return;
        }
}

int SynthEngine::mostRecentHeldNote() const
{
    return heldCount > 0 ? held[heldCount - 1].note : -1;
}

void SynthEngine::buildChord (int rootNote, int chordType, int octaves, int inversion,
                              int* destNotes, int& count) const
{
    const int8_t* intervals = kChordIntervals[clampi (chordType, 0, 7)];
    int tmp[kMaxChordNotes];
    int n = 0;

    for (int i = 0; i < kMaxChordNotes && intervals[i] >= 0; ++i)
        tmp[n++] = intervals[i];

    // Inversion: lift the lowest voices by an octave.
    const int inv = clampi (inversion, 0, 3);

    for (int i = 0; i < n && i < inv; ++i)
        tmp[i] += 12;

    // Register spread: 0 close, 1 alternate tones up, 2 upper tones up.
    const int spread = clampi (octaves, 0, 2);

    for (int i = 1; i < n; ++i)
    {
        if (spread == 1 && (i & 1) != 0)
            tmp[i] += 12;
        else if (spread == 2)
            tmp[i] += 12;
    }

    count = 0;

    for (int i = 0; i < n; ++i)
    {
        const int note = clampi (rootNote + tmp[i], 0, 127);
        destNotes[count++] = note;
    }
}

void SynthEngine::fillVoiceSettings (VoiceSettings& out, const SynthParams& params) const
{
    out = params.voice;
    out.pitchBendSemis = params.pitchBendSemis;
    out.pitchMod1Semis = params.pitchMod1Semis;
    out.pitchMod2Semis = params.pitchMod2Semis;
    out.cutoffModOct = params.cutoffModOct;
    out.resonanceMod = params.resonanceMod;
    out.driveMod = params.driveMod;
    out.glideTime = params.voice.glideTime;
}

Voice* SynthEngine::findVoiceToSteal()
{
    const int limit = std::max (1, std::min (activeLimit, kMaxVoices));

    for (int i = 0; i < limit; ++i)
        if (! voices[i].isActive())
            return &voices[i];

    // Prefer the quietest releasing voice, then the oldest voice overall.
    Voice* best = nullptr;
    float bestLevel = 2.0f;

    for (int i = 0; i < limit; ++i)
        if (voices[i].isReleasing() && voices[i].getEnvLevel() < bestLevel)
        {
            bestLevel = voices[i].getEnvLevel();
            best = &voices[i];
        }

    if (best != nullptr)
        return best;

    best = &voices[0];

    for (int i = 1; i < limit; ++i)
        if (voices[i].getStartOrder() < best->getStartOrder())
            best = &voices[i];

    return best;
}

void SynthEngine::triggerSingle (int midiNote, float velocity, float pan, const SynthParams& params)
{
    VoiceSettings settings;
    fillVoiceSettings (settings, params);

    settings.panL = 0.70710678f;
    settings.panR = 0.70710678f;

    if (std::abs (pan) > 0.0001f)
    {
        const float angle = (clampf (pan, -1.0f, 1.0f) * 0.5f + 0.5f) * kPiF * 0.5f;
        settings.panL = std::cos (angle);
        settings.panR = std::sin (angle);
    }

    // Retrigger an existing voice for the same note instead of stacking.
    for (int i = 0; i < activeLimit; ++i)
        if (voices[i].isActive() && voices[i].getNote() == midiNote)
        {
            voices[i].startNote (midiNote, velocity, true, settings, orderCounter++ & 0xffffu);
            return;
        }

    Voice* v = findVoiceToSteal();

    if (v->isActive())
        v->quickFade (0.006f);

    v->startNote (midiNote, velocity, true, settings, orderCounter++ & 0xffffu);
}

void SynthEngine::triggerRoot (int midiNote, float velocity, const SynthParams& params)
{
    activeLimit = clampi (params.polyphony, 1, kMaxVoices);

    if (params.polyMode != 0)
    {
        // Mono and legato: the chord generator is bypassed, one voice carries the
        // most recent note and glides between them.
        VoiceSettings settings;
        fillVoiceSettings (settings, params);

        if (voices[0].isActive())
            voices[0].steerToNote (midiNote, params.polyMode == 1, settings);
        else
            voices[0].startNote (midiNote, velocity, true, settings, orderCounter++ & 0xffffu);

        monoNote = midiNote;
        return;
    }

    if (! params.chordOn)
    {
        // A single note is still tracked as a one-note group so that release,
        // sustain and voice bookkeeping all share one code path.
        if (groupCount >= kMaxGroups)
        {
            for (int i = 1; i < kMaxGroups; ++i)
                groups[i - 1] = groups[i];
            --groupCount;
        }

        NoteGroup& group = groups[groupCount++];
        group.root = midiNote;
        group.count = 1;
        group.notes[0] = midiNote;
        group.sustained = false;

        triggerSingle (midiNote, velocity, 0.0f, params);
        return;
    }

    int notes[kMaxChordNotes] {};
    int count = 0;
    buildChord (midiNote, params.chordType, params.chordOctaves, params.chordInversion, notes, count);

    count = std::min (count, std::min (kMaxChordNotes, activeLimit));

    if (groupCount >= kMaxGroups)
    {
        for (int i = 1; i < kMaxGroups; ++i)
            groups[i - 1] = groups[i];
        --groupCount;
    }

    NoteGroup& group = groups[groupCount++];
    group.root = midiNote;
    group.count = count;
    group.sustained = false;

    const int strumSamples = (int) (params.chordStrum * 0.10f * (float) sr);

    for (int i = 0; i < count; ++i)
    {
        group.notes[i] = notes[i];

        const float pan = count > 1
                        ? ((float) i / (float) (count - 1) * 2.0f - 1.0f) * params.chordSpread
                        : 0.0f;

        if (i == 0 || strumSamples <= 0 || pendingCount >= kMaxPending)
        {
            triggerSingle (notes[i], velocity, pan, params);
        }
        else
        {
            PendingNote& p = pending[pendingCount++];
            p.note = notes[i];
            p.velocity = velocity;
            p.pan = pan;
            p.delaySamples = i * strumSamples;
        }
    }
}

void SynthEngine::releaseGroup (NoteGroup& group, const SynthParams& params)
{
    (void) params;

    for (int i = 0; i < group.count; ++i)
        for (int v = 0; v < activeLimit; ++v)
            if (voices[v].isActive() && ! voices[v].isReleasing() && voices[v].getNote() == group.notes[i])
                voices[v].stopNote();
}

void SynthEngine::releaseRoot (int midiNote, const SynthParams& params)
{
    if (params.polyMode != 0)
    {
        if (monoNote == midiNote)
        {
            const int next = mostRecentHeldNote();

            if (next >= 0)
            {
                VoiceSettings settings;
                fillVoiceSettings (settings, params);
                voices[0].steerToNote (next, params.polyMode == 1, settings);
                monoNote = next;
            }
            else
            {
                voices[0].stopNote();
                monoNote = -1;
            }
        }
        return;
    }

    for (int g = 0; g < groupCount; ++g)
    {
        if (groups[g].root != midiNote)
            continue;

        if (sustainPedal)
        {
            groups[g].sustained = true;
            return;
        }

        releaseGroup (groups[g], params);

        for (int i = g + 1; i < groupCount; ++i)
            groups[i - 1] = groups[i];

        --groupCount;
        return;
    }
}

void SynthEngine::noteOn (int midiNote, float velocity, const SynthParams& params)
{
    addHeld (midiNote, velocity);
    triggerRoot (midiNote, velocity, params);
}

void SynthEngine::noteOff (int midiNote, const SynthParams& params)
{
    removeHeld (midiNote);
    releaseRoot (midiNote, params);
}

void SynthEngine::setSustainPedal (bool down, const SynthParams& params)
{
    if (down == sustainPedal)
        return;

    sustainPedal = down;

    if (! down)
    {
        for (int g = groupCount - 1; g >= 0; --g)
            if (groups[g].sustained)
            {
                releaseGroup (groups[g], params);

                for (int i = g + 1; i < groupCount; ++i)
                    groups[i - 1] = groups[i];

                --groupCount;
            }
    }
}

void SynthEngine::allNotesOff()
{
    for (auto& v : voices)
        v.stopNote();

    for (auto& p : pending)
        p = PendingNote();

    heldCount = 0;
    pendingCount = 0;
    groupCount = 0;
    monoNote = -1;
}

void SynthEngine::render (float* left, float* right, int numSamples, const SynthParams& params)
{
    activeLimit = clampi (params.polyphony, 1, kMaxVoices);

    VoiceSettings settings;
    fillVoiceSettings (settings, params);

    constexpr int kChunk = 32;
    int pos = 0;

    while (pos < numSamples)
    {
        const int len = std::min (kChunk, numSamples - pos);

        // Fire any strummed chord notes whose delay has elapsed.
        for (int i = pendingCount - 1; i >= 0; --i)
        {
            pending[i].delaySamples -= len;

            if (pending[i].delaySamples <= 0)
            {
                triggerSingle (pending[i].note, pending[i].velocity, pending[i].pan, params);
                pending[i] = pending[--pendingCount];
            }
        }

        for (auto& v : voices)
            if (v.isActive())
                v.renderAdd (left + pos, right + pos, len, settings);

        pos += len;
    }
}

int SynthEngine::getActiveVoiceCount() const noexcept
{
    int n = 0;

    for (auto& v : voices)
        if (v.isActive())
            ++n;

    return n;
}

float SynthEngine::getVoiceLoad() const noexcept
{
    float sum = 0.0f;

    for (auto& v : voices)
        sum += v.getEnvLevel();

    return clampf (sum / (float) std::max (1, activeLimit), 0.0f, 1.0f);
}

} // namespace mkdub
