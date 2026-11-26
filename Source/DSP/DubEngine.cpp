#include "DubEngine.h"

namespace mkdub
{

namespace
{
    constexpr int kControlChunk = 32;

    inline float valueOr (const float* v, Param p, float fallback) noexcept
    {
        const float x = v[(int) p];
        return (x > -1.0e6f && x < 1.0e6f) ? x : fallback;
    }

    inline float panGainL (float pan) noexcept
    {
        return std::cos ((clampf (pan, -1.0f, 1.0f) * 0.5f + 0.5f) * kPiF * 0.5f);
    }

    inline float panGainR (float pan) noexcept
    {
        return std::sin ((clampf (pan, -1.0f, 1.0f) * 0.5f + 0.5f) * kPiF * 0.5f);
    }
} // namespace

void DubEngine::prepare (double sampleRate, int maxBlockSize)
{
    sr = std::max (8000.0, sampleRate);
    maxBlock = std::max (16, maxBlockSize);

    waveBank.initialise();

    synth.prepare (sr, &waveBank);
    echo.prepare (sr, 2.4f);
    reverb.prepare (sr);
    modFx.prepare (sr);
    colour.prepare (sr, kControlChunk * 2);
    dubFilter.prepare (sr);
    limiter.prepare (sr);

    lfo1.prepare (sr);
    lfo2.prepare (sr);
    lfo3.prepare (sr);
    randomLfo.prepare (sr);
    randomLfo.setShape (5);
    envFollower.prepare (sr);

    outputDcL.prepare (sr, 20.0);
    outputDcR.prepare (sr, 20.0);

    // These smoothers are advanced once per control chunk, so their time
    // constants are expressed against the chunk rate (sampleRate / 32).
    const double chunkRate = sr / (double) kControlChunk;
    gainSmoother.setTimeSeconds (chunkRate, 0.02);
    echoSendSmoother.setTimeSeconds (chunkRate, 0.02);
    echoReturnSmoother.setTimeSeconds (chunkRate, 0.02);
    reverbSendSmoother.setTimeSeconds (chunkRate, 0.02);
    reverbReturnSmoother.setTimeSeconds (chunkRate, 0.02);
    dubCutSmoother.setTimeSeconds (chunkRate, 0.012);
    dubResSmoother.setTimeSeconds (chunkRate, 0.012);

    scopeBuffer.assign ((size_t) kScopeSize, 0.0f);

    for (int i = 0; i < kNumParams; ++i)
        values[i] = paramInfo (i).defaultValue;

    reset();
}

void DubEngine::reset()
{
    synth.reset();
    echo.reset();
    reverb.reset();
    modFx.reset();
    colour.reset();

    limiter.reset();
    envFollower.reset();
    outputDcL.reset();
    outputDcR.reset();

    std::fill (std::begin (values), std::end (values), 0.0f);

    for (int i = 0; i < kNumParams; ++i)
        values[i] = paramInfo (i).defaultValue;

    dstCutoffOct = dstResonance = dstPitch1 = dstPitch2 = 0.0f;
    dstFm = dstLevel1 = dstLevel2 = dstPw = 0.0f;
    dstAmp = dstPan = dstEchoTime = dstEchoFb = 0.0f;
    dstEchoTone = dstReverb = dstPhaserRate = dstWidth = dstDrive = 0.0f;

    killGain = 1.0f;

    if (! scopeBuffer.empty())
        std::fill (scopeBuffer.begin(), scopeBuffer.end(), 0.0f);

    gainSmoother.reset (paramInfo (Param::masterGain).defaultValue);
    echoSendSmoother.reset (paramInfo (Param::echoSend).defaultValue);
    echoReturnSmoother.reset (paramInfo (Param::echoReturn).defaultValue);
    reverbSendSmoother.reset (paramInfo (Param::reverbSend).defaultValue);
    reverbReturnSmoother.reset (paramInfo (Param::reverbReturn).defaultValue);
    dubCutSmoother.reset (paramInfo (Param::dubFilterCutoff).defaultValue);
    dubResSmoother.reset (paramInfo (Param::dubFilterReso).defaultValue);

    scopeWrite.store (0, std::memory_order_relaxed);
}

void DubEngine::setTempo (double bpm) noexcept
{
    tempo = (bpm > 20.0 && bpm < 400.0) ? bpm : 120.0;
}

void DubEngine::cacheValues (const float* v)
{
    for (int i = 0; i < kNumParams; ++i)
    {
        const float x = v[i];
        values[i] = (x > -1.0e6f && x < 1.0e6f) ? x : paramInfo (i).defaultValue;
    }
}

void DubEngine::noteOn (int midiNote, float velocity, const float* parameterValues)
{
    cacheValues (parameterValues);

    lastNote = midiNote;
    lastVelocity = clampf (velocity, 0.01f, 1.0f);

    updateModulation (values, 0);
    updateParams (values, 0);

    synth.noteOn (midiNote, lastVelocity, synthParams);
}

void DubEngine::noteOff (int midiNote, const float* parameterValues)
{
    cacheValues (parameterValues);
    updateParams (values, 0);
    synth.noteOff (midiNote, synthParams);
}

void DubEngine::allNotesOff (const float* parameterValues)
{
    cacheValues (parameterValues);
    updateParams (values, 0);
    synth.allNotesOff();
}

void DubEngine::setSustainPedal (bool down, const float* parameterValues)
{
    sustainDown = down;
    cacheValues (parameterValues);
    updateParams (values, 0);
    synth.setSustainPedal (down, synthParams);
}

void DubEngine::setPitchBend (float normalised) noexcept
{
    bendNormalised = clampf (normalised, -1.0f, 1.0f);
}

void DubEngine::setModWheel (float value) noexcept
{
    modWheelValue = clampf (value, 0.0f, 1.0f);
}

void DubEngine::setAftertouch (float value) noexcept
{
    aftertouchValue = clampf (value, 0.0f, 1.0f);
}

float DubEngine::sourceValue (int sourceIndex) const noexcept
{
    switch (sourceIndex)
    {
        case 1:  return lfo1.getValue();
        case 2:  return lfo2.getValue();
        case 3:  return lfo3.getValue();
        case 4:  return randomLfo.getValue() * clampf (values[(int) Param::randomAmount], 0.0f, 1.0f);
        case 5:  return envFollower.getValue() * 3.0f * clampf (values[(int) Param::envFollowAmount], 0.0f, 1.0f);
        case 6:  return modWheelValue;
        case 7:  return aftertouchValue;
        case 8:  return lastVelocity;
        case 9:  return clampf ((float) (lastNote - 60) / 36.0f, -1.0f, 1.0f);
        case 10: return bendNormalised;
        default: return 0.0f;
    }
}

void DubEngine::updateModulation (const float* v, int numSamples)
{
    const auto p = [v] (Param id) { return v[(int) id]; };

    lfo1.setShape (currentOption (Param::lfo1Shape, p (Param::lfo1Shape)));
    lfo1.setRate (p (Param::lfo1Rate), p (Param::lfo1Sync) > 0.5f,
                  currentOption (Param::lfo1Div, p (Param::lfo1Div)), tempo);
    lfo1.advance (numSamples);

    lfo2.setShape (currentOption (Param::lfo2Shape, p (Param::lfo2Shape)));
    lfo2.setRate (p (Param::lfo2Rate), p (Param::lfo2Sync) > 0.5f,
                  currentOption (Param::lfo2Div, p (Param::lfo2Div)), tempo);
    lfo2.advance (numSamples);

    lfo3.setShape (currentOption (Param::lfo3Shape, p (Param::lfo3Shape)));
    lfo3.setRate (p (Param::lfo3Rate), p (Param::lfo3Sync) > 0.5f,
                  currentOption (Param::lfo3Div, p (Param::lfo3Div)), tempo);
    lfo3.advance (numSamples);

    randomLfo.setRate (p (Param::randomRate), false, 0, tempo);
    randomLfo.advance (numSamples);

    const float l1 = lfo1.getValue();
    const float l2 = lfo2.getValue();
    const float l3 = lfo3.getValue();

    // Reset the destination sums, then accumulate the matrix.
    dstCutoffOct = l1 * p (Param::modDepthFilter) * 2.5f;
    dstPitch1 = l1 * p (Param::modDepthPitch) * 1.2f;
    dstPitch2 = dstPitch1;
    dstEchoTime = l2 * p (Param::modDepthDelay) * 0.28f;
    dstAmp = l3 * p (Param::modDepthAmp);
    dstResonance = dstFm = dstLevel1 = dstLevel2 = dstPw = 0.0f;
    dstPan = dstEchoFb = dstEchoTone = dstReverb = dstPhaserRate = dstWidth = 0.0f;
    dstDrive = 0.0f;

    for (int slot = 0; slot < kNumMatrixSlots; ++slot)
    {
        const Param srcParam = (Param) ((int) Param::matrixSrc1 + slot * 3);
        const Param dstParam = (Param) ((int) Param::matrixDst1 + slot * 3);
        const Param amtParam = (Param) ((int) Param::matrixAmt1 + slot * 3);

        const int src = currentOption (srcParam, v[(int) srcParam]);
        const int dst = currentOption (dstParam, v[(int) dstParam]);
        const float amount = v[(int) amtParam];

        if (src == 0 || dst == 0 || std::abs (amount) < 1.0e-4f)
            continue;

        const float s = sourceValue (src) * amount;

        switch (dst)
        {
            case 1:  dstCutoffOct += s * 3.0f; break;
            case 2:  dstResonance += s * 0.5f; break;
            case 3:  dstPitch1 += s * 12.0f; break;
            case 4:  dstPitch2 += s * 12.0f; break;
            case 5:  dstFm += s * 5.0f; break;
            case 6:  dstLevel1 += s; break;
            case 7:  dstLevel2 += s; break;
            case 8:  dstPw += s * 0.4f; break;
            case 9:  dstAmp += s; break;
            case 10: dstPan += s; break;
            case 11: dstEchoTime += s * 0.5f; break;
            case 12: dstEchoFb += s * 0.5f; break;
            case 13: dstEchoTone += s * 0.6f; break;
            case 14: dstReverb += s * 0.5f; break;
            case 15: dstPhaserRate += s * 2.0f; break;
            case 16: dstWidth += s; break;
            case 17: dstDrive += s * 12.0f; break;
            default: break;
        }
    }

    filterLfoPhase.store (l1, std::memory_order_relaxed);
}

void DubEngine::updateParams (const float* v, int numSamples)
{
    const auto p = [v] (Param id) { return v[(int) id]; };
    (void) numSamples;

    // ---- echo ------------------------------------------------------------
    float echoMs = p (Param::echoTime);

    if (p (Param::echoSync) > 0.5f && tempo > 20.0)
    {
        const int div = currentOption (Param::echoDiv, p (Param::echoDiv));
        echoMs = (float) (kDivisionBeats[clampi (div, 0, 11)] * 60000.0 / tempo);
    }

    echoMs *= (1.0f + dstEchoTime);

    echoParams.timeMs = clampf (echoMs, 5.0f, 2000.0f);
    echoParams.feedback = clampf (p (Param::echoFeedback) + dstEchoFb, 0.0f, 1.15f);
    echoParams.send = echoSendSmoother.process (clampf (p (Param::echoSend), 0.0f, 1.0f));
    echoParams.returnLevel = echoReturnSmoother.process (clampf (p (Param::echoReturn), 0.0f, 1.2f));
    echoParams.tone = clampf (p (Param::echoTone) + dstEchoTone, 0.0f, 1.0f);
    echoParams.drive = clampf (p (Param::echoDrive), 0.0f, 1.0f);
    echoParams.mode = currentOption (Param::echoMode, p (Param::echoMode));
    echoParams.heads = clampi ((int) std::lround (p (Param::echoHeads)), 1, 7);
    echoParams.headSpread = clampf (p (Param::headSpread), 0.0f, 1.0f);
    echoParams.tapeAge = clampf (p (Param::tapeAge), 0.0f, 1.0f);
    echoParams.wowFlutter = clampf (p (Param::wowFlutter), 0.0f, 1.0f);
    echoParams.width = clampf (p (Param::echoWidth), 0.0f, 1.0f);
    echoParams.dubDepth = clampf (p (Param::dubDepth), 0.0f, 1.0f);
    echoParams.infinite = p (Param::infiniteEcho) > 0.5f;
    echoParams.freeze = p (Param::freeze) > 0.5f;

    // ---- reverb ----------------------------------------------------------
    reverbParams.mode = currentOption (Param::reverbMode, p (Param::reverbMode));
    reverbParams.send = reverbSendSmoother.process (clampf (p (Param::reverbSend) + dstReverb, 0.0f, 1.0f));
    reverbParams.returnLevel = reverbReturnSmoother.process (clampf (p (Param::reverbReturn), 0.0f, 1.0f));
    reverbParams.size = clampf (p (Param::reverbSize), 0.0f, 1.0f);
    reverbParams.damp = clampf (p (Param::reverbDamp), 0.0f, 1.0f);
    reverbParams.preDelayMs = clampf (p (Param::reverbPreDelay), 0.0f, 200.0f);
    reverbParams.shimmer = clampf (p (Param::reverbShimmer), 0.0f, 1.0f);
    reverbParams.width = clampf (p (Param::reverbWidth), 0.0f, 1.0f);
    reverbParams.modAmount = clampf (p (Param::reverbMod), 0.0f, 1.0f);

    // ---- modulation FX ---------------------------------------------------
    modFxParams.chorusRate = clampf (p (Param::chorusRate), 0.01f, 20.0f);
    modFxParams.chorusDepth = clampf (p (Param::chorusDepth), 0.0f, 1.0f);
    modFxParams.chorusMix = clampf (p (Param::chorusMix), 0.0f, 1.0f);
    modFxParams.phaserRate = clampf (p (Param::phaserRate) + dstPhaserRate, 0.01f, 20.0f);
    modFxParams.phaserDepth = clampf (p (Param::phaserDepth), 0.0f, 1.0f);
    modFxParams.phaserFeedback = clampf (p (Param::phaserFeedback), 0.0f, 0.95f);
    modFxParams.phaserMix = clampf (p (Param::phaserMix), 0.0f, 1.0f);
    modFxParams.flangerRate = clampf (p (Param::flangerRate), 0.01f, 20.0f);
    modFxParams.flangerDepth = clampf (p (Param::flangerDepth), 0.0f, 1.0f);
    modFxParams.flangerFeedback = clampf (p (Param::flangerFeedback), 0.0f, 0.95f);
    modFxParams.flangerMix = clampf (p (Param::flangerMix), 0.0f, 1.0f);
    modFxParams.vibratoRate = clampf (p (Param::vibratoRate), 0.01f, 20.0f);
    modFxParams.vibratoDepth = clampf (p (Param::vibratoDepth), 0.0f, 1.0f);
    modFxParams.vibratoMix = clampf (p (Param::vibratoMix), 0.0f, 1.0f);

    // ---- colour and master ----------------------------------------------
    colourParams.satDrive = clampf (p (Param::satDrive), 0.0f, 36.0f);
    colourParams.satType = currentOption (Param::satType, p (Param::satType));
    colourParams.satMix = clampf (p (Param::satMix), 0.0f, 1.0f);
    colourParams.crushBits = clampf (p (Param::crushBits), 4.0f, 16.0f);
    colourParams.crushRate = clampf (p (Param::crushRate), 500.0f, 48000.0f);
    colourParams.crushMix = clampf (p (Param::crushMix), 0.0f, 1.0f);
    colourParams.shiftHz = clampf (p (Param::shiftHz), -1000.0f, 1000.0f);
    colourParams.shiftMix = clampf (p (Param::shiftMix), 0.0f, 1.0f);
    colourParams.width = clampf (p (Param::stereoWidth) + dstWidth, 0.0f, 2.0f);
    colourParams.bassMono = clampf (p (Param::bassMono), 0.0f, 1.0f);

    masterParams.gainDb = gainSmoother.process (clampf (p (Param::masterGain), -24.0f, 12.0f));
    masterParams.killSwitch = p (Param::killSwitch) > 0.5f;
    masterParams.limiter = p (Param::limiterOn) > 0.5f;
    masterParams.oversample = p (Param::oversample) > 0.5f;
    masterParams.tune = clampf (p (Param::masterTune), 430.0f, 450.0f);

    // ---- synth -----------------------------------------------------------
    VoiceSettings& vs = synthParams.voice;

    vs.masterTune = (double) masterParams.tune;
    vs.osc1Wave = clampf (p (Param::osc1Wave), 0.0f, 1.0f);
    vs.osc1Level = clampf (p (Param::osc1Level) + dstLevel1, 0.0f, 1.0f);
    vs.osc1Pw = clampf (p (Param::osc1Pw) + dstPw, 0.05f, 0.95f);
    vs.osc1Oct = (int) std::lround (p (Param::osc1Oct));
    vs.osc1Semi = (int) std::lround (p (Param::osc1Semi));
    vs.osc1Fine = p (Param::osc1Fine);
    vs.osc2Wave = clampf (p (Param::osc2Wave), 0.0f, 1.0f);
    vs.osc2Level = clampf (p (Param::osc2Level) + dstLevel2, 0.0f, 1.0f);
    vs.osc2Oct = (int) std::lround (p (Param::osc2Oct));
    vs.osc2Semi = (int) std::lround (p (Param::osc2Semi));
    vs.osc2Fine = p (Param::osc2Fine);
    vs.fmAmount = clampf (p (Param::fmAmount) + dstFm, 0.0f, 12.0f);
    vs.fmRatio = clampf (p (Param::fmRatio), 0.25f, 16.0f);
    vs.subLevel = clampf (p (Param::subLevel), 0.0f, 1.0f);
    vs.subOct = (int) std::lround (p (Param::subOct));
    vs.noiseLevel = clampf (p (Param::noiseLevel), 0.0f, 1.0f);
    vs.noiseColor = clampf (p (Param::noiseColor), 0.0f, 1.0f);
    vs.ringMod = clampf (p (Param::ringMod), 0.0f, 1.0f);
    vs.unisonVoices = clampi ((int) std::lround (p (Param::unisonVoices)), 1, 8);
    vs.unisonDetune = clampf (p (Param::unisonDetune), 0.0f, 80.0f);
    vs.unisonSpread = clampf (p (Param::unisonSpread), 0.0f, 1.0f);
    vs.drift = clampf (p (Param::drift), 0.0f, 1.0f);
    vs.cutoff = clampf (p (Param::cutoff), 15.0f, 20000.0f);
    vs.resonance = clampf (p (Param::resonance), 0.0f, 1.0f);
    vs.filterDrive = clampf (p (Param::filterDrive), 0.0f, 36.0f);
    vs.filterType = currentOption (Param::filterType, p (Param::filterType));
    vs.keyTrack = clampf (p (Param::keyTrack), 0.0f, 1.0f);
    vs.envAmount = clampf (p (Param::envAmount), -1.0f, 1.0f);
    vs.fAttack = clampf (p (Param::filterEnvA), 0.0005f, 30.0f);
    vs.fDecay = clampf (p (Param::filterEnvD), 0.0005f, 30.0f);
    vs.fSustain = clampf (p (Param::filterEnvS), 0.0f, 1.0f);
    vs.fRelease = clampf (p (Param::filterEnvR), 0.0005f, 30.0f);
    vs.aAttack = clampf (p (Param::ampEnvA), 0.0005f, 30.0f);
    vs.aDecay = clampf (p (Param::ampEnvD), 0.0005f, 30.0f);
    vs.aSustain = clampf (p (Param::ampEnvS), 0.0f, 1.0f);
    vs.aRelease = clampf (p (Param::ampEnvR), 0.0005f, 30.0f);
    vs.velSens = clampf (p (Param::velSens), 0.0f, 1.0f);
    vs.glideTime = clampf (p (Param::glideTime), 0.0f, 5.0f);

    const float bendRange = clampf (p (Param::pitchBendRange), 0.0f, 24.0f);

    synthParams.polyMode = currentOption (Param::polyMode, p (Param::polyMode));
    synthParams.polyphony = clampi ((int) std::lround (p (Param::polyphony)), 1, SynthEngine::kMaxVoices);
    synthParams.pitchBendSemis = bendNormalised * bendRange;
    synthParams.pitchMod1Semis = dstPitch1;
    synthParams.pitchMod2Semis = dstPitch2;
    synthParams.cutoffModOct = dstCutoffOct;
    synthParams.resonanceMod = dstResonance;
    synthParams.driveMod = dstDrive;

    synthParams.chordOn = p (Param::chordOn) > 0.5f;
    synthParams.chordType = currentOption (Param::chordType, p (Param::chordType));
    synthParams.chordOctaves = (int) std::lround (p (Param::chordOctaves));
    synthParams.chordInversion = (int) std::lround (p (Param::chordInversion));
    synthParams.chordStrum = clampf (p (Param::chordStrum), 0.0f, 1.0f);
    synthParams.chordSpread = clampf (p (Param::chordSpread), -1.0f, 1.0f);

    synthParams.voice.gainTrim = 1.0f;
}

void DubEngine::process (float* left, float* right, int numSamples, const float* parameterValues)
{
    if (left == nullptr || right == nullptr || numSamples <= 0)
        return;

    ScopedDenormalGuard denormalGuard;

    cacheValues (parameterValues);

    const uint32_t scopeStart = scopeWrite.load (std::memory_order_relaxed);
    uint32_t scopeIndex = scopeStart;

    int pos = 0;

    while (pos < numSamples)
    {
        const int len = std::min (kControlChunk, numSamples - pos);

        updateModulation (values, len);
        updateParams (values, len);

        float* l = left + pos;
        float* r = right + pos;

        std::fill (l, l + len, 0.0f);
        std::fill (r, r + len, 0.0f);

        synth.render (l, r, len, synthParams);

        activeVoices.store (synth.getActiveVoiceCount(), std::memory_order_relaxed);

        // Envelope follower for the modulation matrix.
        float chunkPeak = 0.0f;

        for (int i = 0; i < len; ++i)
        {
            chunkPeak = std::max (chunkPeak, std::max (std::abs (l[i]), std::abs (r[i])));
            envFollower.process (std::max (std::abs (l[i]), std::abs (r[i])));
        }

        envValue.store (envFollower.getValue(), std::memory_order_relaxed);
        synthLevel.store (chunkPeak, std::memory_order_relaxed);

        // Tremolo, pan and the dub kill switch act on everything downstream.
        const float ampGain = clampf (1.0f + dstAmp * 0.5f, 0.0f, 1.5f);

        const float panValue = clampf (dstPan, -1.0f, 1.0f);
        const float gl = panGainL (panValue) * 1.4142f * ampGain;
        const float gr = panGainR (panValue) * 1.4142f * ampGain;

        const float targetKill = masterParams.killSwitch ? 0.0f : 1.0f;
        const float killCoeff = 1.0f - std::exp (-(float) len / (0.006f * (float) sr));

        for (int i = 0; i < len; ++i)
        {
            killGain += (targetKill - killGain) * killCoeff;

            l[i] *= gl * killGain;
            r[i] *= gr * killGain;
        }

        modFx.process (l, r, len, modFxParams);

        echo.process (l, r, len, echoParams);
        reverb.process (l, r, len, reverbParams);

        colour.process (l, r, len, colourParams, masterParams.oversample);

        dubFilter.process (l, r, len,
                           currentOption (Param::dubFilterMode, values[(int) Param::dubFilterMode]),
                           dubCutSmoother.process (values[(int) Param::dubFilterCutoff]),
                           dubResSmoother.process (values[(int) Param::dubFilterReso]),
                           values[(int) Param::dubFilterLfo],
                           values[(int) Param::dubFilterRate]);

        for (int i = 0; i < len; ++i)
        {
            l[i] = outputDcL.process (l[i]);
            r[i] = outputDcR.process (r[i]);
        }

        limiter.process (l, r, len, masterParams.gainDb, masterParams.limiter);

        // Scope: decimated capture for the editor.
        for (int i = 0; i < len; ++i)
        {
            scopeBuffer[(size_t) (scopeIndex & (uint32_t) (kScopeSize - 1))] = 0.5f * (l[i] + r[i]);
            ++scopeIndex;
        }

        pos += len;
    }

    scopeWrite.store (scopeIndex, std::memory_order_relaxed);

    echoEnergy.store (echo.getEnergy(), std::memory_order_relaxed);
    reverbEnergy.store (reverb.getEnergy(), std::memory_order_relaxed);
    masterPeak.store (limiter.getPeak(), std::memory_order_relaxed);
    peakL.store (limiter.getPeakL(), std::memory_order_relaxed);
    peakR.store (limiter.getPeakR(), std::memory_order_relaxed);
    gainReduction.store (limiter.getGainReduction(), std::memory_order_relaxed);
}

float DubEngine::getLfoValue (int index) const noexcept
{
    switch (index)
    {
        case 0: return lfo1.getValue();
        case 1: return lfo2.getValue();
        case 2: return lfo3.getValue();
        default: return 0.0f;
    }
}

int DubEngine::copyScope (float* dest, int maxSamples) const noexcept
{
    if (dest == nullptr || scopeBuffer.empty())
        return 0;

    const int count = std::min (maxSamples, kScopeSize);
    const uint32_t write = scopeWrite.load (std::memory_order_relaxed);

    for (int i = 0; i < count; ++i)
    {
        const uint32_t index = (write - (uint32_t) (count - i)) & (uint32_t) (kScopeSize - 1);
        dest[i] = scopeBuffer[(size_t) index];
    }

    return count;
}

} // namespace mkdub
